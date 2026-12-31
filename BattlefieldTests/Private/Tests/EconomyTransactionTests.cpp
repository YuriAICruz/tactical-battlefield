// Phase E2: transfers, the ledger and multi-resource transactions.

#include <limits>
#include <thread>

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
/** Setup plus a merchant; the player has 100 coins, 10 wood, 5 stone. */
void Stocked(FEconomy& economy)
{
	Setup(economy);
	economy.CreateAccount("merchant", EOwnerKind::Merchant, {{"coins", 50}, {"food", 8}});
	economy.Grant("player", {{"coins", 100}, {"wood", 10}, {"stone", 5}});
}

int64_t Held(const FEconomy& economy, const std::string& resource)
{
	return economy.GetBalance("player", resource);
}

FNeed Need(const std::string& resource, int64_t amount)
{
	return {{{{resource, amount}}}};
}

FExchange ForPlayer(std::vector<FNeed> needs, std::vector<FQuantity> rewards = {})
{
	FExchange request;
	request.storage = "player";
	request.needs = std::move(needs);
	request.rewards = std::move(rewards);
	return request;
}
}

ECONOMY_TEST(EarnFromSourceTest) // T11
bool EarnFromSourceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	TestTrue(TEXT("Unknown source"),
		economy.Earn("player", "quest", {{"coins", 1}}).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Register"), economy.RegisterSource({"quest", {"coins"}, 10}) == EEconomyError::None);
	TestTrue(TEXT("Twice"), economy.RegisterSource({"quest", {}, 10}) == EEconomyError::DuplicateId);
	TestTrue(TEXT("Earn"), bool(economy.Earn("player", "quest", {{"coins", 10}})));
	TestTrue(TEXT("Over the limit"),
		economy.Earn("player", "quest", {{"coins", 11}}).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Wrong resource"),
		economy.Earn("player", "quest", {{"wood", 1}}).error == EEconomyError::NotAllowed);
	TestEqual(TEXT("Balance"), Held(economy, "coins"), int64_t(10));
	TestEqual(TEXT("From the mint"), economy.GetBalance(EconomyAccounts::kMint, "coins"), int64_t(-10));
	return true;
}

ECONOMY_TEST(SpendTest) // T12
bool SpendTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	TestTrue(TEXT("Spend"), bool(economy.Consume("player", {{"coins", 30}})));
	TestEqual(TEXT("Left"), Held(economy, "coins"), int64_t(70));
	TestEqual(TEXT("Gone to the sink"), economy.GetBalance(EconomyAccounts::kSink, "coins"), int64_t(30));
	return true;
}

ECONOMY_TEST(ReceiveFromEntityTest) // T13, T14
bool ReceiveFromEntityTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	economy.CreateAccount("npc", EOwnerKind::Npc, {{"coins", 9}});
	TestTrue(TEXT("From an npc"), bool(economy.Transfer("npc", "player", {{"coins", 9}})));
	TestTrue(TEXT("From a merchant"), bool(economy.Transfer("merchant", "player", {{"coins", 1}})));
	TestEqual(TEXT("Player"), Held(economy, "coins"), int64_t(110));
	TestEqual(TEXT("Npc"), economy.GetBalance("npc", "coins"), int64_t(0));
	TestEqual(TEXT("Merchant"), economy.GetBalance("merchant", "coins"), int64_t(49));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	return true;
}

ECONOMY_TEST(TransferIsAtomicTest) // T15
bool TransferIsAtomicTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	const size_t records = economy.GetHistory().size();
	const FEconomyResult result = economy.Transfer("player", "merchant", {{"coins", 10}, {"wood", 2}, {"food", 1}});
	TestTrue(TEXT("The last line fails"), result.error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Nothing moved"), Held(economy, "coins") == 100 && Held(economy, "wood") == 10 &&
		economy.GetBalance("merchant", "coins") == 50);
	TestEqual(TEXT("No record"), economy.GetHistory().size(), records);
	return true;
}

ECONOMY_TEST(TransferInsufficientFundsTest) // T16, T17
bool TransferInsufficientFundsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	TestTrue(TEXT("Too much"),
		economy.Transfer("player", "merchant", {{"coins", 101}}).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Unknown"), economy.Transfer("player", "ghost", {{"coins", 1}}).error ==
		EEconomyError::UnknownAccount);
	TestTrue(TEXT("Empty"), economy.Transfer("", "merchant", {{"coins", 1}}).error == EEconomyError::UnknownAccount);
	TestTrue(TEXT("Same"), economy.Transfer("player", "player", {{"coins", 1}}).error ==
		EEconomyError::InvalidArgument);
	TestTrue(TEXT("System"), economy.Transfer(EconomyAccounts::kMint, "player", {{"coins", 1}}).error ==
		EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(TransferIncompatibleResourceTest) // T18
bool TransferIncompatibleResourceTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	FResourceDef fame = Resource("fame");
	fame.transferable = false;
	economy.RegisterResource(fame);
	economy.Grant("player", {{"fame", 3}});
	TestTrue(TEXT("Not transferable"),
		economy.Transfer("player", "merchant", {{"fame", 1}}).error == EEconomyError::NotAllowed);
	TestTrue(TEXT("Unknown"),
		economy.Transfer("player", "merchant", {{"gold", 1}}).error == EEconomyError::UnknownResource);
	economy.SetResourceEnabled("stone", false);
	TestTrue(TEXT("Disabled"),
		economy.Transfer("player", "merchant", {{"stone", 1}}).error == EEconomyError::ResourceDisabled);
	FStorage till = *economy.FindStorage("merchant");
	till.maxByResource["wood"] = 0;
	economy.UpdateStorage(till);
	TestTrue(TEXT("Not accepted by the receiver"),
		economy.Transfer("player", "merchant", {{"wood", 1}}).error == EEconomyError::OverCapacity);
	return true;
}

ECONOMY_TEST(TransferCreatesRecordTest) // T19, T41, T43, T44, T45
bool TransferCreatesRecordTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	const size_t before = economy.GetHistory().size();
	TestTrue(TEXT("Time"), economy.AdvanceTo(7) == EEconomyError::None);
	TestTrue(TEXT("Never back"), economy.AdvanceTo(6) == EEconomyError::InvalidArgument);
	const FEconomyResult result = economy.Transfer("player", "merchant", {{"coins", 4}});
	const std::vector<FTransaction> history = economy.GetHistory();
	TestEqual(TEXT("Exactly one"), history.size(), before + 1);
	const FTransaction& record = history.back();
	TestEqual(TEXT("Id"), record.id, result.transactionId);
	TestEqual(TEXT("Tick"), record.tick, int64_t(7));
	TestTrue(TEXT("Type"), record.type == ETransactionType::Transfer);
	TestTrue(TEXT("Accounts, resource, amount"), record.postings.size() == 2 &&
		record.postings[0].account == "player" && record.postings[0].amount == -4 &&
		record.postings[1].account == "merchant" && record.postings[1].amount == 4 &&
		record.postings[1].resource == "coins");
	economy.Consume("player", {{"coins", 1}});
	economy.RegisterSource({"s", {}, 5});
	economy.Earn("player", "s", {{"coins", 1}});
	TestEqual(TEXT("Each operation leaves one"), economy.GetHistory().size(), before + 3);
	return true;
}

ECONOMY_TEST(ConcurrentTransfersStayConsistentTest) // T20
bool ConcurrentTransfersStayConsistentTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	for (const char* id : {"a", "b", "c"})
	{
		economy.CreateAccount(id, EOwnerKind::Npc, {{"coins", 20}});
	}
	const char* ids[] = {"a", "b", "c"};
	std::vector<std::thread> threads;
	for (int t = 0; t < 6; ++t)
	{
		threads.emplace_back([&economy, &ids, t]
		{
			for (int i = 0; i < 500; ++i)
			{
				economy.Transfer(ids[(t + i) % 3], ids[(t + i + 1 + t % 2) % 3], {{"coins", 1 + i % 25}});
				economy.GetBalance(ids[i % 3], "coins");
			}
		});
	}
	for (std::thread& thread : threads)
	{
		thread.join();
	}
	int64_t total = 0;
	for (const char* id : ids)
	{
		TestTrue(TEXT("Never negative"), economy.GetBalance(id, "coins") >= 0);
		total += economy.GetBalance(id, "coins");
	}
	TestEqual(TEXT("Nothing created or lost"), total, int64_t(60));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	const std::vector<FTransaction> history = economy.GetHistory();
	bool numbered = true;
	for (size_t i = 0; i < history.size(); ++i)
	{
		numbered = numbered && history[i].id == static_cast<int64_t>(i) + 1;
	}
	TestTrue(TEXT("Ids in order"), numbered);
	return true;
}

ECONOMY_TEST(RecordIdsAreUniqueTest) // T42, T46
bool RecordIdsAreUniqueTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	economy.Transfer("player", "merchant", {{"coins", 4}});
	FEconomy loaded;
	loaded.Import(economy.Export());
	const FEconomyResult next = loaded.Grant("player", {{"coins", 1}});
	int64_t previous = 0;
	for (const FTransaction& record : loaded.GetHistory())
	{
		TestTrue(TEXT("Increasing"), record.id > previous);
		previous = record.id;
	}
	TestEqual(TEXT("Continues after a load"), previous, next.transactionId);
	FResourceDef coins = *loaded.FindResource("coins");
	coins.value = 9;
	coins.name = "Crowns";
	loaded.UpdateResource(coins);
	TestEqual(TEXT("Amount unchanged"), loaded.GetHistory()[1].postings[1].amount, int64_t(100));
	return true;
}

ECONOMY_TEST(RecordKeepsAmountTest) // T46
bool RecordKeepsAmountTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	const FEconomyResult paid = economy.Grant("player", {{"coins", 100}});
	FResourceDef coins = *economy.FindResource("coins");
	coins.value = 9;
	coins.name = "Crowns";
	economy.UpdateResource(coins);
	economy.Consume("player", {{"coins", 40}});
	const std::vector<FTransaction> history = economy.GetHistory();
	TestEqual(TEXT("Original record"), history[0].id, paid.transactionId);
	TestEqual(TEXT("Original amount"), history[0].postings[1].amount, int64_t(100));
	return true;
}

ECONOMY_TEST(HistoryQueriesTest) // T47, T48, T49
bool HistoryQueriesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Setup(economy);
	economy.CreateAccount("npc", EOwnerKind::Npc);
	economy.AdvanceTo(1);
	economy.Grant("player", {{"coins", 10}});
	economy.AdvanceTo(2);
	economy.Grant("npc", {{"coins", 3}});
	economy.AdvanceTo(3);
	economy.Transfer("player", "npc", {{"coins", 1}});
	FHistoryFilter filter;
	filter.account = "player";
	std::vector<FTransaction> found = economy.GetHistory(filter);
	TestTrue(TEXT("By account, both directions, in order"),
		found.size() == 2 && found[0].id == 1 && found[1].id == 3);
	filter.account = "npc";
	TestEqual(TEXT("Receiver too"), economy.GetHistory(filter).size(), size_t(2));
	filter = {};
	filter.type = ETransactionType::Grant;
	TestEqual(TEXT("By type"), economy.GetHistory(filter).size(), size_t(2));
	filter = {};
	filter.fromTick = 2;
	filter.toTick = 3;
	TestEqual(TEXT("Both ends included"), economy.GetHistory(filter).size(), size_t(2));
	filter.fromTick = 4;
	filter.toTick = 9;
	TestTrue(TEXT("Empty range"), economy.GetHistory(filter).empty());
	FEconomy loaded;
	loaded.Import(economy.Export());
	filter = {};
	filter.account = "player";
	TestEqual(TEXT("Index rebuilt on load"), loaded.GetHistory(filter).size(), size_t(2));
	return true;
}

ECONOMY_TEST(LedgerCannotBeModifiedTest) // T50
bool LedgerCannotBeModifiedTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	std::vector<FTransaction> copy = economy.GetHistory();
	copy[0].postings.clear();
	copy.clear();
	FEconomyState state = economy.Export();
	state.ledger.clear();
	TestTrue(TEXT("The ledger is untouched"),
		!economy.GetHistory().empty() && !economy.GetHistory()[0].postings.empty());
	return true;
}

ECONOMY_TEST(SeveralResourcesTest) // T101, T102, T103
bool SeveralResourcesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	TestTrue(TEXT("Costs"), bool(economy.Exchange(ForPlayer({Need("wood", 3), Need("stone", 2)}))));
	TestTrue(TEXT("Both taken"), Held(economy, "wood") == 7 && Held(economy, "stone") == 3);
	TestTrue(TEXT("Rewards"), bool(economy.Exchange(ForPlayer({}, {{"food", 2}, {"coins", 5}}))));
	TestTrue(TEXT("Both given"), Held(economy, "food") == 2 && Held(economy, "coins") == 105);
	const size_t records = economy.GetHistory().size();
	TestTrue(TEXT("Both at once"), bool(economy.Exchange(ForPlayer({Need("wood", 7)}, {{"food", 1}}))));
	TestTrue(TEXT("One record"), economy.GetHistory().size() == records + 1 &&
		economy.GetHistory().back().type == ETransactionType::Trade);
	FExchange trade = ForPlayer({Need("coins", 5)}, {{"food", 2}});
	trade.counterparty = "merchant";
	TestTrue(TEXT("With a counterparty"), bool(economy.Exchange(trade)));
	TestTrue(TEXT("Merchant"), economy.GetBalance("merchant", "coins") == 55 &&
		economy.GetBalance("merchant", "food") == 6);
	TestEqual(TEXT("Sum"), Sum(economy, "food"), int64_t(0));
	return true;
}

ECONOMY_TEST(MultiResourceIsAtomicTest) // T104, T105
bool MultiResourceIsAtomicTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	FStorage bag = *economy.FindStorage("player");
	bag.maxByResource["food"] = 1;
	economy.UpdateStorage(bag);
	TestTrue(TEXT("The reward does not fit"), economy.Exchange(ForPlayer({Need("wood", 1)}, {{"food", 2}})).error ==
		EEconomyError::OverCapacity);
	TestEqual(TEXT("The cost is kept"), Held(economy, "wood"), int64_t(10));
	const FEconomyResult result = economy.Exchange(ForPlayer({Need("wood", 1), Need("stone", 9)}, {{"food", 1}}));
	TestTrue(TEXT("Refused"), result.error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Names what is missing"),
		result.left.size() == 1 && result.left[0].resource == "stone" && result.left[0].amount == 4);
	TestTrue(TEXT("Nothing taken or given"), Held(economy, "wood") == 10 && Held(economy, "food") == 0);
	TestTrue(TEXT("Two needs for one resource add up"),
		economy.Exchange(ForPlayer({Need("wood", 6), Need("wood", 6)})).error == EEconomyError::BelowMinimum);
	return true;
}

ECONOMY_TEST(PartialRewardIsScaledTest) // decision 9
bool PartialRewardIsScaledTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	// 5 of 8 stone and all of the wood: the reward follows the stone.
	FExchange request = ForPlayer({Need("stone", 8), Need("wood", 2)}, {{"food", 10}});
	request.partial = true;
	const FEconomyResult result = economy.Exchange(request);
	TestTrue(TEXT("Applied"), bool(result) && Held(economy, "stone") == 0 && Held(economy, "wood") == 8);
	TestEqual(TEXT("10 * 5/8, rounded down"), Held(economy, "food"), int64_t(6));
	TestTrue(TEXT("Both shortfalls"), result.left.size() == 2 && result.left[0].amount == 3 &&
		result.left[1].resource == "food" && result.left[1].amount == 4);
	// Two lines of one resource are one cost: 8 of 16 wood.
	FExchange twice = ForPlayer({Need("wood", 8), Need("wood", 8)}, {{"food", 10}});
	twice.partial = true;
	TestTrue(TEXT("Applied again"), bool(economy.Exchange(twice)));
	TestEqual(TEXT("Half"), Held(economy, "food"), int64_t(11));
	FExchange nothing = ForPlayer({Need("wood", 1)}, {{"food", 10}});
	nothing.partial = true;
	TestTrue(TEXT("Nothing to pay with"), bool(economy.Exchange(nothing)));
	TestEqual(TEXT("No reward"), Held(economy, "food"), int64_t(11));
	FExchange whole = ForPlayer({Need("coins", 10)}, {{"food", 3}});
	whole.partial = true;
	TestTrue(TEXT("Paid in full"), bool(economy.Exchange(whole)));
	TestEqual(TEXT("Full reward"), Held(economy, "food"), int64_t(14));
	return true;
}

ECONOMY_TEST(PartialOnlyWhenConfiguredTest) // T106
bool PartialOnlyWhenConfiguredTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	FExchange request = ForPlayer({Need("stone", 8), Need("wood", 2)});
	TestFalse(TEXT("Refused by default"), bool(economy.Exchange(request)));
	request.partial = true;
	const FEconomyResult result = economy.Exchange(request);
	TestTrue(TEXT("Applied"), bool(result) && Held(economy, "stone") == 0 && Held(economy, "wood") == 8);
	TestTrue(TEXT("Reports the rest"), result.left.size() == 1 && result.left[0].amount == 3);
	return true;
}

ECONOMY_TEST(MinimumQuantitiesTest) // T107
bool MinimumQuantitiesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	FNeed wealth{{{{"coins", 100, 0, true}}}};
	TestTrue(TEXT("Held"), bool(economy.Exchange(ForPlayer({wealth, Need("wood", 1)}))));
	TestEqual(TEXT("Not spent"), Held(economy, "coins"), int64_t(100));
	wealth.options[0][0].amount = 101;
	TestTrue(TEXT("Not held"),
		economy.Exchange(ForPlayer({wealth, Need("wood", 1)})).error == EEconomyError::BelowMinimum);
	TestEqual(TEXT("Nothing else taken"), Held(economy, "wood"), int64_t(9));
	return true;
}

ECONOMY_TEST(KeptResourcesAreNotSpentTest) // T107, review
bool KeptResourcesAreNotSpentTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	const FNeed pay{{{{"coins", 60}}}};
	const FNeed hold{{{{"coins", 60, 0, true}}}};
	TestTrue(TEXT("Spent coins do not count as held"),
		economy.Exchange(ForPlayer({pay, hold})).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("In either order"),
		economy.Exchange(ForPlayer({hold, pay})).error == EEconomyError::BelowMinimum);
	FExchange partial = ForPlayer({FNeed{{{{"wood", 1}, {"food", 1, 0, true}}}}});
	partial.partial = true;
	TestTrue(TEXT("A missing condition refuses a partial exchange"),
		economy.Exchange(partial).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Nothing taken"), Held(economy, "coins") == 100 && Held(economy, "wood") == 10);
	economy.RegisterSource({"mine", {}, 10});
	TestTrue(TEXT("Two lines share one limit"), economy.Earn("player", "mine", {{"wood", 10}, {"wood", 10}}).error ==
		EEconomyError::NotAllowed);
	FHistoryFilter page;
	page.limit = 1;
	page.afterId = 1;
	const std::vector<FTransaction> found = economy.GetHistory(page);
	TestTrue(TEXT("One page"), found.size() == 1 && found[0].id == 2);
	return true;
}

ECONOMY_TEST(AlternativeResourcesTest) // T108, T109
bool AlternativeResourcesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	// 20 wood, or 4 stone, or 2 stone and 10 coins.
	const FNeed material{{{{"wood", 20}}, {{"stone", 4}}, {{"stone", 2}, {"coins", 10}}}};
	TestTrue(TEXT("First payable"), bool(economy.Exchange(ForPlayer({material}))));
	TestTrue(TEXT("Stone"), Held(economy, "stone") == 1 && Held(economy, "wood") == 10);
	TestTrue(TEXT("None payable"), economy.Exchange(ForPlayer({material})).error == EEconomyError::BelowMinimum);
	economy.Grant("player", {{"stone", 2}});
	FNeed chosen = material;
	chosen.choice = 2;
	TestTrue(TEXT("A chosen combination"), bool(economy.Exchange(ForPlayer({chosen}))));
	TestTrue(TEXT("Both taken"), Held(economy, "stone") == 1 && Held(economy, "coins") == 90);
	chosen.choice = 3;
	TestTrue(TEXT("No such choice"),
		economy.Exchange(ForPlayer({chosen})).error == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(FixedAndPercentCostsTest) // T110
bool FixedAndPercentCostsTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	const auto share = [](const std::string& resource, int32_t bp) { return FNeed{{{{resource, 0, bp}}}}; };
	TestTrue(TEXT("Quarter, rounded up"), bool(economy.Exchange(ForPlayer({share("stone", 2500)}))));
	TestEqual(TEXT("5 - 2"), Held(economy, "stone"), int64_t(3));
	TestTrue(TEXT("All"), bool(economy.Exchange(ForPlayer({share("wood", 10000)}))));
	TestEqual(TEXT("None left"), Held(economy, "wood"), int64_t(0));
	TestTrue(TEXT("A share of nothing is nothing"), bool(economy.Exchange(ForPlayer({share("food", 5000)}))));
	TestTrue(TEXT("Zero is not a cost"),
		economy.Exchange(ForPlayer({share("coins", 0)})).error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Over 100%"),
		economy.Exchange(ForPlayer({share("coins", 10001)})).error == EEconomyError::InvalidArgument);
	const int64_t huge = std::numeric_limits<int64_t>::max();
	economy.CreateAccount("rich", EOwnerKind::Npc, {{"food", huge - 100}});
	FExchange half = ForPlayer({share("food", 5000)});
	half.storage = "rich";
	TestTrue(TEXT("Huge balance"), bool(economy.Exchange(half)));
	TestEqual(TEXT("Exact"), economy.GetBalance("rich", "food"), (huge - 100) / 2);
	return true;
}

ECONOMY_TEST(ExchangeReplayTest) // T104 with a request key
bool ExchangeReplayTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	Stocked(economy);
	FExchange request = ForPlayer({Need("coins", 60)}, {{"food", 1}});
	request.requestKey = "craft:1";
	TestTrue(TEXT("First"), bool(economy.Exchange(request)));
	TestTrue(TEXT("Again"), economy.Exchange(request).replayed);
	TestTrue(TEXT("Once"), Held(economy, "coins") == 40 && Held(economy, "food") == 1);
	request.rewards[0].amount = 2;
	TestTrue(TEXT("Other request"), economy.Exchange(request).error == EEconomyError::DuplicateRequest);
	return true;
}
