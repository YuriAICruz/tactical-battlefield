// Phase E1b: storages, capacity, weight and volume.

#include "Tests/EconomyTestsHelper.h"

using namespace EconomyTests;

namespace
{
FStorage Store(const std::string& id, const std::string& account)
{
	FStorage storage;
	storage.id = id;
	storage.account = account;
	return storage;
}

/** wood (category material, weight 2, volume 3), stone (material, weight 5) and food (no size). */
void SetupSizes(FEconomy& economy)
{
	FResourceDef wood = Resource("wood");
	wood.category = "material";
	wood.weight = 2;
	wood.volume = 3;
	FResourceDef stone = Resource("stone");
	stone.category = "material";
	stone.weight = 5;
	economy.RegisterResource(wood);
	economy.RegisterResource(stone);
	economy.RegisterResource(Resource("food"));
	economy.CreateAccount("player", EOwnerKind::Player);
	economy.CreateAccount("npc", EOwnerKind::Npc);
}
}

ECONOMY_TEST(CapacityPerResourcePerAccountTest) // T96
bool CapacityPerResourcePerAccountTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	SetupSizes(economy);
	FStorage small = *economy.FindStorage("player");
	small.maxByResource["wood"] = 10;
	FStorage large = *economy.FindStorage("npc");
	large.maxByResource["wood"] = 100;
	TestTrue(TEXT("Limits"), economy.UpdateStorage(small) == EEconomyError::None &&
		economy.UpdateStorage(large) == EEconomyError::None);
	TestTrue(TEXT("Player full"), economy.Grant("player", {{"wood", 11}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Player at limit"), bool(economy.Grant("player", {{"wood", 10}})));
	TestTrue(TEXT("Npc takes more"), bool(economy.Grant("npc", {{"wood", 90}})));
	TestTrue(TEXT("Other resources are free"), bool(economy.Grant("player", {{"food", 500}})));
	return true;
}

ECONOMY_TEST(WeightAndVolumeTest) // T97
bool WeightAndVolumeTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	SetupSizes(economy);
	FStorage bag = Store("bag", "player");
	bag.maxWeight = 20;
	bag.maxVolume = 12;
	TestTrue(TEXT("Created"), economy.CreateStorage(bag) == EEconomyError::None);
	TestTrue(TEXT("Wood: volume is the limit (4 units)"),
		economy.Grant("bag", {{"wood", 5}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Four fit"), bool(economy.Grant("bag", {{"wood", 4}})));
	TestEqual(TEXT("Weight"), economy.GetStorageUsage("bag").weight, int64_t(8));
	TestEqual(TEXT("Volume"), economy.GetStorageUsage("bag").volume, int64_t(12));
	TestTrue(TEXT("Stone: weight is the limit"),
		economy.Grant("bag", {{"stone", 3}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Two stones fit"), bool(economy.Grant("bag", {{"stone", 2}})));
	TestTrue(TEXT("The two amounts of one request count together"),
		economy.Grant("bag", {{"food", 1}, {"stone", 1}}).error == EEconomyError::OverCapacity);
	return true;
}

ECONOMY_TEST(LimitsByResourceAndCategoryTest) // T98
bool LimitsByResourceAndCategoryTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	SetupSizes(economy);
	FStorage shed = Store("shed", "player");
	shed.maxByCategory["material"] = 10;
	shed.maxByResource["wood"] = 8;
	economy.CreateStorage(shed);
	TestTrue(TEXT("Resource limit is the stricter"),
		economy.Grant("shed", {{"wood", 9}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Wood"), bool(economy.Grant("shed", {{"wood", 7}})));
	TestTrue(TEXT("Category limit counts both"),
		economy.Grant("shed", {{"stone", 4}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("Rest of the category"), bool(economy.Grant("shed", {{"stone", 3}})));
	TestTrue(TEXT("Another category"), bool(economy.Grant("shed", {{"food", 99}})));
	shed.maxByResource["wood"] = -1;
	TestTrue(TEXT("Bad limit"), economy.UpdateStorage(shed) == EEconomyError::InvalidArgument);
	return true;
}

ECONOMY_TEST(OverCapacityFollowsPolicyTest) // T99
bool OverCapacityFollowsPolicyTest::RunTest(const FString& Parameters)
{
	for (const EOverflowPolicy policy : {EOverflowPolicy::Refuse, EOverflowPolicy::Partial, EOverflowPolicy::Discard})
	{
		FEconomy economy;
		SetupSizes(economy);
		FStorage pile = Store("pile", "player");
		pile.maxByResource["wood"] = 4;
		pile.overflow = policy;
		economy.CreateStorage(pile);
		economy.Grant("player", {{"wood", 10}});
		const FEconomyResult result = economy.Move("player", "pile", {{"wood", 6}});
		const int64_t kept = economy.GetStorageBalance("player", "wood");
		const int64_t stored = economy.GetStorageBalance("pile", "wood");
		if (policy == EOverflowPolicy::Refuse)
		{
			TestTrue(TEXT("Refused"), result.error == EEconomyError::OverCapacity && kept == 10 && stored == 0);
			continue;
		}
		TestTrue(TEXT("Reports what was left"), bool(result) && result.left.size() == 1 && result.left[0].amount == 2);
		TestEqual(TEXT("Stored"), stored, int64_t(4));
		TestEqual(TEXT("Source"), kept, policy == EOverflowPolicy::Partial ? int64_t(6) : int64_t(4));
		TestEqual(TEXT("Sum"), Sum(economy, "wood"), int64_t(0));
		if (policy == EOverflowPolicy::Partial)
		{
			TestTrue(TEXT("Nothing fits"), economy.Move("player", "pile", {{"wood", 1}}).error ==
				EEconomyError::OverCapacity);
		}
	}
	return true;
}

ECONOMY_TEST(RequestAmountsShareTheRoomTest) // review
bool RequestAmountsShareTheRoomTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	SetupSizes(economy);
	FStorage bag = Store("bag", "player");
	bag.maxWeight = 10; // wood weighs 2, stone 5
	economy.CreateStorage(bag);
	TestTrue(TEXT("Each fits alone, not together"),
		economy.Grant("bag", {{"wood", 3}, {"stone", 1}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("The same resource twice"),
		economy.Grant("bag", {{"wood", 3}, {"wood", 3}}).error == EEconomyError::OverCapacity);
	TestTrue(TEXT("A storage into itself"),
		economy.Move("bag", "bag", {{"wood", 1}}).error == EEconomyError::InvalidArgument);
	bag.overflow = EOverflowPolicy::Partial;
	economy.UpdateStorage(bag);
	const FEconomyResult result = economy.Grant("bag", {{"wood", 3}, {"stone", 1}});
	TestTrue(TEXT("The first takes its room, the second is left"),
		bool(result) && result.left.size() == 1 && result.left[0].resource == "stone");
	TestEqual(TEXT("Wood in"), economy.GetStorageBalance("bag", "wood"), int64_t(3));
	return true;
}

ECONOMY_TEST(MultipleStoragesTest) // T100
bool MultipleStoragesTest::RunTest(const FString& Parameters)
{
	FEconomy economy;
	SetupSizes(economy);
	TestTrue(TEXT("Bank"), economy.CreateStorage(Store("bank", "player")) == EEconomyError::None);
	TestEqual(TEXT("Two storages"), economy.GetStorages("player").size(), size_t(2));
	economy.Grant("player", {{"food", 6}});
	TestTrue(TEXT("Move"), bool(economy.Move("player", "bank", {{"food", 4}})));
	TestEqual(TEXT("Carried"), economy.GetStorageBalance("player", "food"), int64_t(2));
	TestEqual(TEXT("Banked"), economy.GetStorageBalance("bank", "food"), int64_t(4));
	TestEqual(TEXT("Account total"), economy.GetBalance("player", "food"), int64_t(6));
	TestTrue(TEXT("A storage cannot go negative"),
		economy.Consume("player", {{"food", 3}}).error == EEconomyError::BelowMinimum);
	TestTrue(TEXT("Not between accounts"),
		economy.Move("player", "npc", {{"food", 1}}).error == EEconomyError::InvalidArgument);
	TestTrue(TEXT("Unknown account"), economy.CreateStorage(Store("x", "ghost")) == EEconomyError::UnknownAccount);
	TestTrue(TEXT("Taken id"), economy.CreateStorage(Store("npc", "player")) == EEconomyError::DuplicateId);
	TestTrue(TEXT("Account over a storage id"),
		economy.CreateAccount("bank", EOwnerKind::Npc) == EEconomyError::DuplicateId);
	FResourceDef capped = Resource("badge");
	capped.maxBalance = 3;
	economy.RegisterResource(capped);
	economy.Grant("bank", {{"badge", 3}});
	TestTrue(TEXT("The maximum is for the whole account"),
		economy.Grant("player", {{"badge", 1}}).error == EEconomyError::AboveMaximum);
	FEconomy loaded;
	loaded.Import(economy.Export());
	TestEqual(TEXT("Totals after a load"), loaded.GetBalance("player", "food"), int64_t(6));
	return true;
}
