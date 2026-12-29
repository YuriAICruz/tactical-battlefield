// Phases E5 and E5b: schedules, wages, deposits, restrictions and availability.

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
/** Setup plus a worker, a boss with 100 coins and a forest holding 30 wood. */
void World(FEconomy& economy)
{
	Setup(economy);
	economy.CreateAccount("worker", EOwnerKind::Npc);
	economy.CreateAccount("boss", EOwnerKind::Establishment, {{"coins", 100}});
	economy.CreateAccount("forest", EOwnerKind::World, {{"wood", 30}});
}

FSchedule Every(const std::string& id, const std::string& from, const std::string& to, int64_t amount,
	int64_t every = 10)
{
	FSchedule schedule;
	schedule.id = id;
	schedule.from = from;
	schedule.to = to;
	schedule.resource = "coins";
	schedule.amount = amount;
	schedule.next = every;
	schedule.every = every;
	return schedule;
}

int64_t Held(const FEconomy& economy, const std::string& account, const std::string& resource = "coins")
{
	return economy.GetBalance(account, resource);
}
}

ECONOMY_TEST(RecurringIncomeAndExpenseTest) // T51, T52
bool RecurringIncomeAndExpenseTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	TestTrue(TEXT("Income"), economy.AddSchedule(Every("rent", "", "player", 7)) == EEconomyError::None);
	TestTrue(TEXT("Expense"), economy.AddSchedule(Every("upkeep", "boss", "", 3)) == EEconomyError::None);
	TestTrue(TEXT("Twice"), economy.AddSchedule(Every("rent", "", "player", 1)) == EEconomyError::DuplicateId);
	TestTrue(TEXT("Nowhere"), economy.AddSchedule(Every("x", "", "", 1)) == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Ghost"), economy.AddSchedule(Every("x", "", "ghost", 1)) == EEconomyError::UnknownAccount);
	for (int64_t tick = 1; tick <= 30; ++tick)
	{
		economy.AdvanceTo(tick);
	}
	TestEqual(TEXT("Every period"), Held(economy, "player"), int64_t(21));
	TestEqual(TEXT("Paid"), Held(economy, "boss"), int64_t(91));
	TestEqual(TEXT("Sum"), Sum(economy, "coins"), int64_t(0));
	TestTrue(TEXT("In use"), economy.RemoveResource("coins") == EEconomyError::ResourceInUse);
	return true;
}

ECONOMY_TEST(EventsRunAtTheirTickTest) // T53, T56
bool EventsRunAtTheirTickTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	FSchedule gift = Every("gift", "boss", "worker", 100);
	gift.every = 0;
	gift.next = 5;
	FSchedule after = Every("after", "worker", "player", 100);
	after.every = 0;
	after.next = 5;
	FSchedule never = Every("never", "boss", "player", 1);
	economy.AddSchedule(gift);
	economy.AddSchedule(after);
	economy.AddSchedule(never);
	TestTrue(TEXT("Cancel"), economy.CancelSchedule("never") == EEconomyError::None);
	TestTrue(TEXT("Cancelled already"), economy.CancelSchedule("never") == EEconomyError::InvalidArgument);
	economy.AdvanceTo(4);
	TestEqual(TEXT("Not before"), Held(economy, "worker"), int64_t(0));
	economy.AdvanceTo(20);
	TestEqual(TEXT("Creation order"), Held(economy, "player"), int64_t(100));
	TestEqual(TEXT("Recorded at its tick"), economy.GetHistory().back().tick, int64_t(5));
	TestTrue(TEXT("Once"), !economy.FindSchedule("gift"));
	TestEqual(TEXT("Time"), economy.GetTick(), int64_t(20));
	return true;
}

ECONOMY_TEST(MissedEventsFollowPolicyTest) // T54
bool MissedEventsFollowPolicyTest::RunTest(const FString& Parameters)
{
	const auto after = [](EMissedPolicy policy, int64_t tick, int32_t cap = 100)
	{
		FEconomy economy;
		World(economy);
		FSchedule schedule = Every("pay", "", "player", 1);
		schedule.missed = policy;
		schedule.maxCatchUp = cap;
		economy.AddSchedule(schedule);
		economy.AdvanceTo(tick);
		return Held(economy, "player") * 1000 + economy.FindSchedule("pay")->next;
	};
	TestEqual(TEXT("All"), after(EMissedPolicy::RunAll, 45), int64_t(4050));
	TestEqual(TEXT("Capped"), after(EMissedPolicy::RunAll, 45, 2), int64_t(2050));
	TestEqual(TEXT("Once"), after(EMissedPolicy::RunOnce, 45), int64_t(1050));
	TestEqual(TEXT("Skipped"), after(EMissedPolicy::Skip, 45), int64_t(50));
	TestEqual(TEXT("On time"), after(EMissedPolicy::Skip, 40), int64_t(1050));
	return true;
}

ECONOMY_TEST(PauseAndResumeTest) // T55
bool PauseAndResumeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	FSchedule saved = Every("saved", "", "worker", 1);
	saved.payPaused = true;
	economy.AddSchedule(Every("dropped", "", "player", 1));
	economy.AddSchedule(saved);
	economy.PauseSchedule("dropped");
	economy.PauseSchedule("saved");
	economy.AdvanceTo(35);
	TestTrue(TEXT("Paused"), Held(economy, "player") == 0 && Held(economy, "worker") == 0);
	TestTrue(TEXT("Resume"), economy.ResumeSchedule("dropped") == EEconomyError::None);
	economy.ResumeSchedule("saved");
	TestTrue(TEXT("Not paused"), economy.ResumeSchedule("saved") == EEconomyError::InvalidArgument);
	economy.AdvanceTo(40);
	TestEqual(TEXT("Paused periods dropped"), Held(economy, "player"), int64_t(1));
	TestEqual(TEXT("Paused periods paid"), Held(economy, "worker"), int64_t(4));
	return true;
}

ECONOMY_TEST(ConfigurableWagesTest) // T57, T58
bool ConfigurableWagesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.CreateAccount("cook", EOwnerKind::Npc);
	economy.CreateAccount("inn", EOwnerKind::Establishment, {{"food", 10}});
	economy.AddSchedule(Every("w1", "boss", "worker", 12, 7));
	FSchedule meals = Every("w2", "inn", "cook", 2, 3);
	meals.resource = "food";
	economy.AddSchedule(meals);
	for (int64_t tick = 1; tick <= 14; ++tick)
	{
		economy.AdvanceTo(tick);
	}
	TestTrue(TEXT("Coins"), Held(economy, "worker") == 24 && Held(economy, "boss") == 76);
	TestTrue(TEXT("Food"), Held(economy, "cook", "food") == 8 && Held(economy, "inn", "food") == 2);
	return true;
}

ECONOMY_TEST(UnpaidWagesFollowRulesTest) // T59
bool UnpaidWagesFollowRulesTest::RunTest(const FString& Parameters)
{
	const auto run = [this](EUnpaidPolicy policy, int64_t& paid, int64_t& owed)
	{
		FEconomy economy;
		World(economy);
		FSchedule wage = Every("wage", "boss", "worker", 80);
		wage.unpaid = policy;
		economy.AddSchedule(wage);
		economy.AdvanceTo(20);
		paid = Held(economy, "worker");
		owed = economy.FindSchedule("wage")->owed;
		if (policy == EUnpaidPolicy::Debt)
		{
			economy.Grant("boss", {{"coins", 200}});
			economy.AdvanceTo(30);
			TestEqual(TEXT("Debt paid with the next"), Held(economy, "worker"), int64_t(240));
			TestEqual(TEXT("Nothing owed"), economy.FindSchedule("wage")->owed, int64_t(0));
		}
	};
	int64_t paid = 0;
	int64_t owed = 0;
	run(EUnpaidPolicy::Skip, paid, owed);
	TestTrue(TEXT("Skip"), paid == 80 && owed == 0);
	run(EUnpaidPolicy::Partial, paid, owed);
	TestTrue(TEXT("Partial"), paid == 100 && owed == 0);
	run(EUnpaidPolicy::Debt, paid, owed);
	TestTrue(TEXT("Debt"), paid == 100 && owed == 60);
	return true;
}

ECONOMY_TEST(NpcEconomyRunsWithoutPlayerTest) // T76
bool NpcEconomyRunsWithoutPlayerTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.AddSchedule(Every("sales", "", "boss", 5));
	economy.AddSchedule(Every("wage", "boss", "worker", 5));
	int recorded = 0;
	economy.OnTransaction = [&recorded](const FTransaction& record)
	{
		recorded += record.type == ETransactionType::Scheduled ? 1 : 0;
	};
	economy.AdvanceTo(1000);
	TestEqual(TEXT("Earned and paid"), Held(economy, "worker"), int64_t(500));
	TestEqual(TEXT("Boss"), Held(economy, "boss"), int64_t(100));
	TestEqual(TEXT("Reported"), recorded, 200);
	return true;
}

ECONOMY_TEST(ReplacedScheduleKeepsItsStateTest) // review: a new revision
bool ReplacedScheduleKeepsItsStateTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	FSchedule wage = Every("wage", "worker", "player", 30);
	wage.unpaid = EUnpaidPolicy::Debt;
	TestTrue(TEXT("Not running"), economy.ReplaceSchedule(wage) == EEconomyError::InvalidArgument);
	economy.AddSchedule(wage);
	economy.AdvanceTo(10);
	economy.PauseSchedule("wage");
	const FSchedule before = *economy.FindSchedule("wage");
	TestEqual(TEXT("It owes"), before.owed, int64_t(30));
	FSchedule raised = wage;
	raised.amount = 50;
	raised.next = 999;
	TestTrue(TEXT("Replaced"), economy.ReplaceSchedule(raised) == EEconomyError::None);
	FSchedule after = *economy.FindSchedule("wage");
	TestEqual(TEXT("New terms"), after.amount, int64_t(50));
	TestTrue(TEXT("Same state"), after.owed == 30 && after.paused && after.next == before.next &&
		after.order == before.order);
	raised.to = "ghost";
	TestTrue(TEXT("Checked"), economy.ReplaceSchedule(raised) == EEconomyError::UnknownAccount);
	raised.to = "player";
	raised.unpaid = EUnpaidPolicy::Skip;
	economy.ReplaceSchedule(raised);
	TestEqual(TEXT("No debts kept without them"), economy.FindSchedule("wage")->owed, int64_t(0));
	return true;
}

ECONOMY_TEST(CraftingAndProductionTest) // T121, T122
bool CraftingAndProductionTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.Grant("player", {{"wood", 4}, {"stone", 2}});
	FExchange recipe;
	recipe.storage = "player";
	recipe.needs = {{{{{"wood", 3}}}}, {{{{"stone", 2}}}}};
	recipe.rewards = {{"food", 1}};
	TestTrue(TEXT("Craft"), bool(economy.Exchange(recipe)));
	TestTrue(TEXT("Consumed"), Held(economy, "player", "wood") == 1 && Held(economy, "player", "stone") == 0);
	TestTrue(TEXT("Missing"), !economy.Exchange(recipe));
	TestEqual(TEXT("To the sink"), Held(economy, EconomyAccounts::kSink, "wood"), int64_t(3));
	FStorage bag = *economy.FindStorage("player");
	bag.maxByResource["food"] = 1;
	economy.UpdateStorage(bag);
	TestTrue(TEXT("Production is bounded"),
		economy.Grant("player", {{"food", 1}}).error == EEconomyError::OverCapacity);
	return true;
}

ECONOMY_TEST(GatherAndRegenerateTest) // T123, T124, T125
bool GatherAndRegenerateTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	TestTrue(TEXT("Gather"), bool(economy.Transfer("forest", "player", {{"wood", 25}})));
	TestTrue(TEXT("Moved"), Held(economy, "forest", "wood") == 5 && Held(economy, "player", "wood") == 25);
	TestTrue(TEXT("Not below empty"),
		economy.Transfer("forest", "player", {{"wood", 6}}).error == EEconomyError::BelowMinimum);
	economy.Transfer("forest", "player", {{"wood", 5}});
	TestTrue(TEXT("Empty"), !economy.Transfer("forest", "player", {{"wood", 1}}));
	FSchedule grow = Every("grow", "", "forest", 8, 2);
	grow.resource = "wood";
	grow.upTo = 20;
	economy.AddSchedule(grow);
	economy.AdvanceTo(2);
	TestEqual(TEXT("Rate"), Held(economy, "forest", "wood"), int64_t(8));
	economy.AdvanceTo(50);
	TestEqual(TEXT("Up to the maximum"), Held(economy, "forest", "wood"), int64_t(20));
	TestEqual(TEXT("Sum"), Sum(economy, "wood"), int64_t(0));
	return true;
}

ECONOMY_TEST(TradeBetweenEntitiesTest) // T126, T127
bool TradeBetweenEntitiesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.Grant("player", {{"coins", 50}});
	const size_t records = economy.GetHistory().size();
	FExchange trade;
	trade.storage = "player";
	trade.counterparty = "forest";
	trade.needs = {{{{{"coins", 10}}}}};
	trade.rewards = {{"wood", 4}};
	TestTrue(TEXT("Goods and payment"), bool(economy.Exchange(trade)));
	TestEqual(TEXT("One record"), economy.GetHistory().size(), records + 1);
	TestTrue(TEXT("Both sides"), Held(economy, "forest") == 10 && Held(economy, "forest", "wood") == 26);
	FPrice price;
	price.item = "wood";
	price.merchant = "forest";
	price.buy = {{"coins", 2}};
	economy.SetPrice(price);
	price.merchant = "boss";
	price.buy = {{"coins", 5}};
	economy.SetPrice(price);
	TestTrue(TEXT("Two traders, two prices"),
		economy.QuotePurchase("player", "forest", "wood", 1).price[0].amount == 2 &&
		economy.QuotePurchase("player", "boss", "wood", 1).price[0].amount == 5);
	return true;
}

ECONOMY_TEST(RestrictedResourcesTest) // T128
bool RestrictedResourcesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.Grant("player", {{"coins", 50}});
	FRestriction rule;
	rule.regions = {"north"};
	rule.factions = {"militia"};
	rule.establishments = {"mill"};
	TestTrue(TEXT("Set"), economy.SetRestriction("wood", rule) == EEconomyError::None);
	const FContext good{"north", "militia", "mill"};
	for (const FContext& bad : {FContext{}, FContext{"south", "militia", "mill"}, FContext{"north", "church", "mill"},
			FContext{"north", "militia", "inn"}})
	{
		TestTrue(TEXT("Refused"),
			economy.Transfer("forest", "player", {{"wood", 1}}, {}, bad).error == EEconomyError::NotAllowed);
	}
	TestTrue(TEXT("Allowed there"), bool(economy.Transfer("forest", "player", {{"wood", 1}}, {}, good)));
	FPrice price;
	price.merchant = "forest";
	price.item = "wood";
	price.buy = {{"coins", 1}};
	economy.SetPrice(price);
	TestTrue(TEXT("Buying too"), !economy.Purchase("player", "forest", "wood", 1));
	TestTrue(TEXT("Buying there"), bool(economy.Purchase("player", "forest", "wood", 1, {}, good)));
	FExchange trade;
	trade.storage = "player";
	trade.rewards = {{"wood", 1}};
	TestTrue(TEXT("Exchange"), economy.Exchange(trade).error == EEconomyError::NotAllowed);
	trade.context = good;
	TestTrue(TEXT("Exchange there"), bool(economy.Exchange(trade)));
	economy.SetRestriction("wood", {});
	TestTrue(TEXT("Lifted"), bool(economy.Transfer("forest", "player", {{"wood", 1}})));
	return true;
}

ECONOMY_TEST(EventsMakeUnavailableTest) // T129
bool EventsMakeUnavailableTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	const auto gather = [&economy](const std::string& region)
	{
		return bool(economy.Transfer("forest", "player", {{"wood", 1}}, {}, {region, "", ""}));
	};
	economy.SetUnavailable("wood", "north", 10);
	TestTrue(TEXT("Off there"), !gather("north") && gather("south"));
	economy.AdvanceTo(10);
	TestTrue(TEXT("Back by time"), gather("north"));
	economy.SetUnavailable("wood");
	TestTrue(TEXT("Off everywhere"), !gather("north") && !gather(""));
	economy.AdvanceTo(1000);
	TestTrue(TEXT("Until restored"), !economy.IsAllowed("wood", {}));
	TestTrue(TEXT("Restore"), economy.RestoreAvailability("wood") == EEconomyError::None);
	TestTrue(TEXT("Back"), gather(""));
	return true;
}

ECONOMY_TEST(ConsistentEverywhereTest) // T130
bool ConsistentEverywhereTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	World(economy);
	economy.Grant("player", {{"coins", 100}, {"wood", 50}});
	FStorage chest;
	chest.id = "chest";
	chest.account = "player";
	chest.maxByResource["wood"] = 10;
	chest.overflow = EOverflowPolicy::Partial;
	economy.CreateStorage(chest);
	const char* places[] = {"player", "chest", "boss", "worker", "forest"};
	uint32_t seed = 99;
	for (int i = 0; i < 1000; ++i)
	{
		seed = seed * 1103515245u + 12345u;
		const std::string from = places[(seed >> 8) % 5];
		const std::string to = places[(seed >> 16) % 5];
		const std::vector<FQuantity> amounts = {{(seed >> 5) % 2 != 0 ? "wood" : "coins", 1 + (seed >> 24) % 20}};
		if (!economy.Transfer(from, to, amounts))
		{
			economy.Move(from, to, amounts);
		}
	}
	TestTrue(TEXT("Sums"), Sum(economy, "wood") == 0 && Sum(economy, "coins") == 0);
	int64_t wood = 0;
	bool negative = false;
	for (const char* account : {"player", "boss", "worker", "forest"})
	{
		wood += Held(economy, account, "wood");
		negative = negative || Held(economy, account, "wood") < 0 || Held(economy, account) < 0;
	}
	TestEqual(TEXT("Nothing created or lost"), wood, int64_t(80));
	TestFalse(TEXT("Never negative"), negative);
	TestTrue(TEXT("The chest limit held"), economy.GetStorageBalance("chest", "wood") <= 10);
	return true;
}
