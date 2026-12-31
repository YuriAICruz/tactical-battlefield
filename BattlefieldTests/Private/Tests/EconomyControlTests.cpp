// Phase E3: conversion, fees, limits, freezes and corrections.

#include <limits>

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
void SetValue(FEconomy& economy, const std::string& id, int64_t value)
{
	FResourceDef definition = *economy.FindResource(id);
	definition.value = value;
	economy.UpdateResource(definition);
}

/** wood is worth 3, coins 1, stone 6; the player has 100 coins and 10 wood; a bank and a treasury hold nothing. */
void Valued(FEconomy& economy)
{
	Setup(economy);
	SetValue(economy, "coins", 1);
	SetValue(economy, "wood", 3);
	SetValue(economy, "stone", 6);
	economy.CreateAccount("bank", EOwnerKind::Establishment);
	economy.CreateAccount("treasury", EOwnerKind::Establishment);
	economy.Grant("player", {{"coins", 100}, {"wood", 10}});
}

FConversion Rate(const std::string& from, const std::string& to, int64_t num, int64_t den)
{
	FConversion conversion;
	conversion.from = from;
	conversion.to = to;
	conversion.num = num;
	conversion.den = den;
	return conversion;
}

int64_t Held(const FEconomy& economy, const std::string& resource)
{
	return economy.GetBalance("player", resource);
}

FFeeRule Fee(ETransactionType type, int64_t flat, int32_t rateBp, std::vector<FFeeRule::FShare> shares = {})
{
	FFeeRule rule;
	rule.type = type;
	rule.resource = "coins";
	rule.flat = flat;
	rule.rateBp = rateBp;
	rule.shares = std::move(shares);
	return rule;
}
}

ECONOMY_TEST(ResourceToCurrencyTest) // T65, T111, T116
bool ResourceToCurrencyTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Not configured"), economy.Convert("player", "wood", "coins", 1).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Set"), economy.SetConversion(Rate("wood", "coins", 3, 1)) == EEconomyError::None);
	TestTrue(TEXT("Convert"), bool(economy.Convert("player", "wood", "coins", 4)));
	TestTrue(TEXT("Amounts"), Held(economy, "wood") == 6 && Held(economy, "coins") == 112);
	TestTrue(TEXT("The other direction is not"),
		economy.Convert("player", "coins", "wood", 3).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Removed"), economy.RemoveConversion("wood", "coins") == EEconomyError::None &&
		!economy.Convert("player", "wood", "coins", 1));
	return true;
}

ECONOMY_TEST(ConversionRateTest) // T66, T115
bool ConversionRateTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	economy.SetConversion(Rate("coins", "wood", 1, 3));
	const FEconomyResult result = economy.Convert("player", "coins", "wood", 11);
	TestTrue(TEXT("Rounded down"), bool(result) && Held(economy, "wood") == 13);
	TestTrue(TEXT("The unused rest stays"), Held(economy, "coins") == 91 && result.left.size() == 1 &&
		result.left[0].amount == 2);
	TestTrue(TEXT("Nothing for 0"),
		economy.Convert("player", "coins", "wood", 2).error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Negative"), economy.Convert("player", "coins", "wood", -3).error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Too much"),
		economy.Convert("player", "coins", "wood", 3000).error == EEconomyError::BelowMinimum);
	FResourceDef silver = Resource("silver");
	silver.decimals = 2;
	silver.value = 1;
	economy.RegisterResource(silver);
	TestTrue(TEXT("1.00 silver for 1 coin"),
		economy.SetConversion(Rate("coins", "silver", 100, 1)) == EEconomyError::None);
	TestTrue(TEXT("Not 1.01"), economy.SetConversion(Rate("coins", "silver", 101, 1)) == EEconomyError::NotAllowed);
	economy.Convert("player", "coins", "silver", 2);
	TestEqual(TEXT("Decimals"), Held(economy, "silver"), int64_t(200));
	return true;
}

ECONOMY_TEST(ConversionKeepsConsistencyTest) // T67, T119
bool ConversionKeepsConsistencyTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	SetValue(economy, "food", 1);
	economy.SetConversion(Rate("coins", "food", 1, 1));
	economy.SetConversion(Rate("food", "coins", 1, 1));
	for (int i = 0; i < 50; ++i)
	{
		economy.Convert("player", "coins", "food", 7);
		economy.Convert("player", "food", "coins", 7);
	}
	TestTrue(TEXT("One to one conserves"), Held(economy, "coins") == 100 && Held(economy, "food") == 0);
	TestTrue(TEXT("Sums"), Sum(economy, "coins") == 0 && Sum(economy, "food") == 0);
	const size_t records = economy.GetHistory().size();
	FStorage bag = *economy.FindStorage("player");
	bag.maxByResource["food"] = 1;
	economy.UpdateStorage(bag);
	TestTrue(TEXT("Atomic"), economy.Convert("player", "coins", "food", 2).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Nothing changed"), Held(economy, "coins") == 100 && economy.GetHistory().size() == records);
	return true;
}

ECONOMY_TEST(RatesPerPairTest) // T112, T113
bool RatesPerPairTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	economy.SetConversion(Rate("wood", "coins", 2, 1));
	economy.SetConversion(Rate("coins", "wood", 1, 5));
	economy.SetConversion(Rate("stone", "coins", 6, 1));
	economy.SetConversion(Rate("wood", "coins", 1, 1));
	economy.Convert("player", "wood", "coins", 1);
	TestEqual(TEXT("Replaced pair"), Held(economy, "coins"), int64_t(101));
	economy.Convert("player", "coins", "wood", 10);
	TestEqual(TEXT("Its own inverse rate"), Held(economy, "wood"), int64_t(11));
	TestEqual(TEXT("Others kept"), economy.Export().conversions.at({"stone", "coins"}).num, int64_t(6));
	return true;
}

ECONOMY_TEST(ConversionPlacesTest) // T117
bool ConversionPlacesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	FConversion rate = Rate("wood", "coins", 3, 1);
	rate.regions = {"north"};
	rate.establishments = {"sawmill"};
	economy.SetConversion(rate);
	TestTrue(TEXT("Nowhere"), economy.Convert("player", "wood", "coins", 1).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Wrong establishment"),
		economy.Convert("player", "wood", "coins", 1, {"north", "", "inn"}).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Wrong region"),
		economy.Convert("player", "wood", "coins", 1, {"south", "", "sawmill"}).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Allowed"), bool(economy.Convert("player", "wood", "coins", 1, {"north", "", "sawmill"})));
	return true;
}

ECONOMY_TEST(NoCircularExploitTest) // T118, T120
bool NoCircularExploitTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Profit refused"), economy.SetConversion(Rate("wood", "coins", 4, 1)) == EEconomyError::NotAllowed);
	TestTrue(TEXT("Fair"), economy.SetConversion(Rate("wood", "coins", 3, 1)) == EEconomyError::None);
	TestTrue(TEXT("The game lowers it"),
		economy.SetConversion(Rate("wood", "coins", 2, 1)) == EEconomyError::None);
	economy.SetConversion(Rate("wood", "coins", 3, 1));
	FResourceDef coins = *economy.FindResource("coins");
	coins.value = 2;
	TestTrue(TEXT("A value change cannot make it a gain"),
		economy.UpdateResource(coins) == EEconomyError::NotAllowed);
	coins.value = 0;
	TestTrue(TEXT("Nor drop the value"), economy.UpdateResource(coins) == EEconomyError::NotAllowed);
	TestTrue(TEXT("A rate keeps its resources"), economy.RemoveResource("stone") == EEconomyError::None);
	economy.RegisterResource(Resource("gem"));
	SetValue(economy, "gem", 6);
	economy.SetConversion(Rate("gem", "coins", 6, 1));
	TestTrue(TEXT("In use"), economy.RemoveResource("gem") == EEconomyError::ResourceInUse);

	// Every pair at its best rate, then random walks: the reference value never grows.
	const std::pair<const char*, int64_t> resources[] = {{"coins", 1}, {"wood", 3}, {"gem", 6}};
	for (const auto& from : resources)
	{
		for (const auto& to : resources)
		{
			if (from.first != to.first)
			{
				TestTrue(TEXT("Best rate"), economy.SetConversion(
					Rate(from.first, to.first, from.second, to.second)) == EEconomyError::None);
			}
		}
	}
	const auto worth = [&economy, &resources]
	{
		int64_t total = 0;
		for (const auto& [id, value] : resources)
		{
			total += Held(economy, id) * value;
		}
		return total;
	};
	int64_t before = worth();
	uint32_t seed = 12345;
	bool never = true;
	for (int i = 0; i < 2000; ++i)
	{
		seed = seed * 1103515245u + 12345u;
		const int from = (seed >> 8) % 3;
		const int to = (from + 1 + (seed >> 16) % 2) % 3;
		economy.Convert("player", resources[from].first, resources[to].first, 1 + (seed >> 24) % 30);
		never = never && worth() <= before;
		before = worth();
	}
	TestTrue(TEXT("Never gains"), never);
	return true;
}

ECONOMY_TEST(TransactionFeesTest) // T68, T114
bool TransactionFeesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Set"), economy.SetFee(Fee(ETransactionType::Transfer, 2, 1000, {{"treasury", 10000}})) ==
		EEconomyError::None);
	TestTrue(TEXT("Send"), bool(economy.Transfer("player", "bank", {{"coins", 25}})));
	TestEqual(TEXT("Flat 2 plus 10% rounded up"), Held(economy, "coins"), int64_t(70));
	TestEqual(TEXT("Receiver gets it all"), economy.GetBalance("bank", "coins"), int64_t(25));
	TestEqual(TEXT("Fee"), economy.GetBalance("treasury", "coins"), int64_t(5));
	economy.Consume("player", {{"coins", 10}});
	TestEqual(TEXT("Only its type"), Held(economy, "coins"), int64_t(60));
	TestTrue(TEXT("The fee must be affordable"),
		economy.Transfer("player", "bank", {{"coins", 60}}).error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Nothing left"), Held(economy, "coins"), int64_t(60));
	economy.SetConversion(Rate("coins", "wood", 1, 3));
	economy.SetFee(Fee(ETransactionType::Convert, 1, 0));
	economy.Convert("player", "coins", "wood", 30);
	TestEqual(TEXT("Conversion fee, to the sink"), Held(economy, "coins"), int64_t(29));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	TestTrue(TEXT("Removed"), economy.SetFee(Fee(ETransactionType::Transfer, 0, 0)) == EEconomyError::None);
	economy.Transfer("player", "bank", {{"coins", 9}});
	TestEqual(TEXT("No fee"), Held(economy, "coins"), int64_t(20));
	TestTrue(TEXT("Negative"), economy.SetFee(Fee(ETransactionType::Transfer, -1, 0)) ==
		EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(FeeDestinationsTest) // T69
bool FeeDestinationsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Shares must add up"), economy.SetFee(Fee(ETransactionType::Transfer, 7, 0,
		{{"treasury", 5000}})) == EEconomyError::InvalidArgument);
	economy.SetFee(Fee(ETransactionType::Transfer, 7, 0, {{"treasury", 5000}, {"bank", 5000}}));
	economy.CreateAccount("npc", EOwnerKind::Npc);
	economy.Transfer("player", "npc", {{"coins", 10}});
	TestTrue(TEXT("Remainder to the first"),
		economy.GetBalance("treasury", "coins") == 4 && economy.GetBalance("bank", "coins") == 3);
	return true;
}

ECONOMY_TEST(AccountLimitsTest) // T70
bool AccountLimitsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Period needed"),
		economy.SetLimits("player", {{"coins", 10, 15, 0}}) == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Set"), economy.SetLimits("player", {{"coins", 10, 15, 5}}) == EEconomyError::None);
	TestTrue(TEXT("Per transaction"),
		economy.Consume("player", {{"coins", 11}}).error == EEconomyError::LimitExceeded);
	TestTrue(TEXT("Under"), bool(economy.Consume("player", {{"coins", 10}})));
	TestTrue(TEXT("Period"), economy.Transfer("player", "bank", {{"coins", 6}}).error == EEconomyError::LimitExceeded);
	TestTrue(TEXT("Exactly"), bool(economy.Transfer("player", "bank", {{"coins", 5}})));
	TestTrue(TEXT("Incoming is free"), bool(economy.Grant("player", {{"coins", 100}})));
	economy.AdvanceTo(4);
	TestTrue(TEXT("Same period"), !economy.Consume("player", {{"coins", 1}}));
	economy.AdvanceTo(5);
	TestTrue(TEXT("Next period"), bool(economy.Consume("player", {{"coins", 10}})));
	return true;
}

ECONOMY_TEST(LimitsCountWhatLeavesTest) // T70, review
bool LimitsCountWhatLeavesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	economy.Grant("bank", {{"coins", 100}});
	economy.SetLimits("player", {{"coins", 10, 25, 5}});
	// 20 out and 19 back in one exchange is 20 sent, not 1.
	FExchange wash{"player", "bank", {{{{{"coins", 20}}}}}, {{"coins", 19}}};
	TestTrue(TEXT("Per transaction"), economy.Exchange(wash).error == EEconomyError::LimitExceeded);
	wash.needs[0].options[0][0].amount = 10;
	wash.rewards[0].amount = 9;
	TestTrue(TEXT("First"), bool(economy.Exchange(wash)));
	TestTrue(TEXT("Second"), bool(economy.Exchange(wash)));
	TestTrue(TEXT("The period counts both ways out"),
		economy.Exchange(wash).error == EEconomyError::LimitExceeded);
	TestTrue(TEXT("5 more fit"), bool(economy.Consume("player", {{"coins", 5}})));
	TestTrue(TEXT("Not 6"), !economy.Consume("player", {{"coins", 1}}));
	FEconomy loaded;
	loaded.Import(economy.Export());
	TestTrue(TEXT("Still counted after a load"), !loaded.Consume("player", {{"coins", 1}}));
	economy.AdvanceTo(12);
	TestTrue(TEXT("A later window"), bool(economy.Consume("player", {{"coins", 10}})));
	return true;
}

ECONOMY_TEST(FreezeAndUnfreezeTest) // T71, T72
bool FreezeAndUnfreezeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	economy.SetConversion(Rate("coins", "wood", 1, 3));
	economy.RegisterSource({"quest", {}, 100});
	TestTrue(TEXT("Who and why"),
		economy.SetFrozen("player", EFreeze::Outgoing, "", "x").error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Freeze"), bool(economy.SetFrozen("player", EFreeze::Outgoing, "gm", "fraud")));
	const auto frozen = [this](const FEconomyResult& result)
	{
		TestTrue(TEXT("Frozen"), result.error == EEconomyError::Frozen);
	};
	frozen(economy.Consume("player", {{"coins", 1}}));
	frozen(economy.Transfer("player", "bank", {{"coins", 1}}));
	frozen(economy.Convert("player", "coins", "wood", 3));
	frozen(economy.Exchange({"player", "", {{{{{"wood", 1}}}}}}));
	TestTrue(TEXT("Incoming still works"), bool(economy.Grant("player", {{"coins", 1}})));
	economy.SetFrozen("player", EFreeze::Both, "gm", "worse");
	frozen(economy.Grant("player", {{"coins", 1}}));
	frozen(economy.Earn("player", "quest", {{"coins", 1}}));
	TestTrue(TEXT("Corrections pass"), bool(economy.Adjust("player", {{"coins", -1}}, "gm", "fix")));
	FStorage chest;
	chest.id = "chest";
	chest.account = "player";
	economy.CreateStorage(chest);
	TestTrue(TEXT("Its own storages"), bool(economy.Move("player", "chest", {{"coins", 5}})));
	TestTrue(TEXT("Unfreeze"), bool(economy.SetFrozen("player", EFreeze::None, "gm", "cleared")));
	TestTrue(TEXT("Works again"), bool(economy.Consume("player", {{"coins", 1}})));
	FHistoryFilter filter;
	filter.account = "player";
	filter.type = ETransactionType::Freeze;
	const std::vector<FTransaction> changes = economy.GetHistory(filter);
	TestTrue(TEXT("Recorded"), changes.size() == 3 && changes[0].freeze == EFreeze::Outgoing &&
		changes[0].actor == "gm" && changes[0].reason == "fraud" && changes[2].freeze == EFreeze::None);
	return true;
}

ECONOMY_TEST(AdminAdjustmentTest) // T73, T74
bool AdminAdjustmentTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("No actor"),
		economy.Adjust("player", {{"coins", 1}}, "", "why").error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("No reason"),
		economy.Adjust("player", {{"coins", 1}}, "gm", "").error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Up and down"), bool(economy.Adjust("player", {{"coins", 50}, {"wood", -10}}, "gm", "refill")));
	TestTrue(TEXT("Balances"), Held(economy, "coins") == 150 && Held(economy, "wood") == 0);
	const FTransaction record = economy.GetHistory().back();
	TestTrue(TEXT("Audited"),
		record.type == ETransactionType::Adjust && record.actor == "gm" && record.reason == "refill");
	TestTrue(TEXT("Minimum still holds"),
		economy.Adjust("player", {{"coins", -151}}, "gm", "x").error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	FEconomy loaded;
	loaded.Import(economy.Export());
	TestTrue(TEXT("Loads"), bool(loaded.Adjust("player", {{"coins", 1}}, "gm", "again")));
	return true;
}

ECONOMY_TEST(PartialExchangeKeepsTheFeeTest) // review: partial and fees
bool PartialExchangeKeepsTheFeeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	economy.Consume("player", {{"coins", Held(economy, "coins") - 10}});
	economy.SetFee(Fee(ETransactionType::Trade, 1, 1000));
	FExchange request{"player", "", {{{{{"coins", 6}}}}, {{{{"coins", 6}}}}}};
	request.partial = true;
	const FEconomyResult result = economy.Exchange(request);
	TestTrue(TEXT("Not refused"), bool(result));
	// 8 go out and cost a fee of 1 + 1; 9 would cost 2 and need 11.
	TestEqual(TEXT("All used"), Held(economy, "coins"), int64_t(0));
	TestTrue(TEXT("Rest reported"), result.left.size() == 1 && result.left[0].amount == 4);
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	economy.Grant("player", {{"coins", 1}});
	FExchange small{"player", "", {{{{{"coins", 5}}}}}};
	small.partial = true;
	TestTrue(TEXT("A fee that takes everything"), bool(economy.Exchange(small)));
	TestEqual(TEXT("Nothing sent, nothing charged"), Held(economy, "coins"), int64_t(1));
	return true;
}

ECONOMY_TEST(RepeatedTransferAfterARestrictionTest) // review: replay
bool RepeatedTransferAfterARestrictionTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Valued(economy);
	TestTrue(TEXT("Sent"), bool(economy.Transfer("player", "bank", {{"coins", 5}}, "t1")));
	economy.SetUnavailable("coins");
	const FEconomyResult again = economy.Transfer("player", "bank", {{"coins", 5}}, "t1");
	TestTrue(TEXT("The first result"), bool(again) && again.replayed);
	TestTrue(TEXT("Other request, same key"),
		economy.Transfer("player", "bank", {{"coins", 6}}, "t1").error == EEconomyError::DuplicateRequest);
	TestTrue(TEXT("A new one is refused"),
		economy.Transfer("player", "bank", {{"coins", 5}}, "t2").error == EEconomyError::NotAllowed);
	TestEqual(TEXT("Once"), economy.GetBalance("bank", "coins"), int64_t(5));
	return true;
}
