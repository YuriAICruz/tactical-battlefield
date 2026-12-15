#include "Framework/AutomationShim.h"
#include "Core/BaseUnit.h"
#include "Core/BattleController.h"
#include "Core/BattleHistory.h"
#include "Core/StatusEffects/StatusEffect.h"
#include "Tests/TestsHelper.h"

#define BATTLE_HISTORY_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.History." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

namespace
{
	constexpr uint8 kPoisonType = 42;
	constexpr uint8 kStunType = 1; // built-in FStatusEffect

	// Client-defined status effect (as a Lua-backed effect would be).
	class FPoisonStatus : public FBaseStatusEffect
	{
	public:
		explicit FPoisonStatus(FBaseUnit* unit) : FBaseStatusEffect(unit)
		{
		}

		const uint8& GetType() const override
		{
			static const uint8 type = kPoisonType;
			return type;
		}
	};

	FBattleController::FUnitData MakeUnit(const FName& name, ETeams team, FGrid::FGridCoordinate position)
	{
		FBattleController::FUnitData data;
		data.name = name;
		data.team = team;
		data.combatStats = TestsHelper::kBaseCombatStats;
		data.turnResources = TestsHelper::kBaseTurnResources;
		data.weapon = TestsHelper::kCombatWeapon;
		data.position = position;
		data.attributes = {{"STR", 5}, {"level", 1}};
		data.weapons = {TestsHelper::MakeWeapon("sword", 1, 1, 4), TestsHelper::MakeWeapon("bow", 2, 3, 2)};
		return data;
	}

	// Two players at (1,1) (1,2), two enemies at (6,1) (6,2).
	FBattleController::FBattleStartData MakeBattle()
	{
		FBattleController::FBattleStartData data;
		data.units.push_back(MakeUnit("alm", ETeams::Player, {1, 1}));
		data.units.push_back(MakeUnit("celica", ETeams::Player, {1, 2}));
		data.units.push_back(MakeUnit("brigand", ETeams::Enemy, {6, 1}));
		data.units.push_back(MakeUnit("archer", ETeams::Enemy, {6, 2}));
		return data;
	}

	std::vector<FBaseUnit*> LiveUnits(const FBattleController& controller)
	{
		std::vector<FBaseUnit*> units;
		controller.GetQueryController()->GetUnitsForTeam(AllTeams, units);
		return units;
	}

	FBaseUnit* FindByName(const FBattleController& controller, const FName& name)
	{
		for (FBaseUnit* unit : LiveUnits(controller))
		{
			if (unit->GetName() == name)
			{
				return unit;
			}
		}
		return nullptr;
	}
}

BATTLE_HISTORY_TEST(CaptureRestoreRoundTripTest)

bool CaptureRestoreRoundTripTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");
	FBaseUnit* brigand = FindByName(controller, "brigand");
	brigand->AddStatusEffect(kStunType);

	FBattleHistory history;
	const int32 index = history.Capture(controller);
	TestEqual(TEXT("first record index"), index, 0);
	TestEqual(TEXT("record hash is the controller hash"), history.GetRecord(0).hash, controller.GetStateHash());

	// Change everything a record covers.
	controller.MoveUnit(alm, {3, 1});
	alm->SetAttribute("STR", 9);
	alm->EquipWeapon(1);
	alm->AddWeapon(TestsHelper::MakeWeapon("axe", 1, 1, 6));
	alm->AddStatusEffect(kStunType);
	controller.WaitUnit(alm);
	brigand->ReceiveDamage(4);
	brigand->RemoveStatusEffect(kStunType);
	grid.SetTile(5, 5, 3, 77);
	controller.EndTurn();
	TestNotEqual(TEXT("state changed"), controller.GetStateHash(), history.GetRecord(0).hash);

	TestTrue(TEXT("restore succeeds"), history.Restore(controller, 0));
	TestEqual(TEXT("hash back to the record"), controller.GetStateHash(), history.GetRecord(0).hash);

	TestTrue(TEXT("alm pointer kept"), FindByName(controller, "alm") == alm);
	TestTrue(TEXT("alm back at (1,1)"), grid.GetUnitPosition(alm) == FGrid::FGridCoordinate(1, 1));
	TestTrue(TEXT("tile (1,1) holds alm"), controller.GetQueryController()->GetUnitAt({1, 1}) == alm);
	TestNull(TEXT("tile (3,1) is free"), controller.GetQueryController()->GetUnitAt({3, 1}));
	TestEqual(TEXT("alm move refunded"), alm->GetMovementPoints(), TestsHelper::kBaseTurnResources.move);
	TestEqual(TEXT("alm STR"), alm->GetAttribute("STR"), 5);
	TestEqual(TEXT("alm equipped weapon"), alm->GetEquippedWeaponIndex(), 0);
	TestEqual(TEXT("alm weapon count"), static_cast<int32>(alm->GetWeapons().size()), 2);
	TestFalse(TEXT("alm has no stun"), alm->HasStatusType(kStunType));
	TestFalse(TEXT("alm not waited"), alm->HasWaited());
	TestEqual(TEXT("brigand health"), brigand->GetHealth(), 10);
	TestTrue(TEXT("brigand stun back"), brigand->HasStatusType(kStunType));
	TestEqual(TEXT("tile tag"), grid.GetTileTag(5, 5), 0);
	TestEqual(TEXT("tile weight"), static_cast<int32>(grid.TryGetTile(5, 5)->weight), 0);
	TestEqual(TEXT("turn"), controller.GetTurnNumber(), 0);
	TestEqual(TEXT("team"), controller.GetQueryController()->GetCurrentTeam(), ETeams::Player);
	return true;
}

BATTLE_HISTORY_TEST(CanonicalHashTest)

bool CanonicalHashTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");

	FBattleHistory history;
	history.Capture(controller);
	history.Capture(controller);
	TestEqual(TEXT("same state, same hash"), history.GetRecord(0).hash, history.GetRecord(1).hash);
	TestTrue(TEXT("same state, same bytes"), history.GetRecord(0).bytes == history.GetRecord(1).bytes);

	history.Capture(controller, {1, 2, 3});
	TestEqual(TEXT("client data is not part of the hash"), history.GetRecord(2).hash, history.GetRecord(0).hash);

	const uint64 base = controller.GetStateHash();
	alm->SetAttribute("level", 2);
	TestNotEqual(TEXT("attribute changes hash"), controller.GetStateHash(), base);
	alm->SetAttribute("level", 1);
	TestEqual(TEXT("attribute back, hash back"), controller.GetStateHash(), base);

	grid.SetTileTag(9, 9, 1);
	TestNotEqual(TEXT("tile tag changes hash"), controller.GetStateHash(), base);
	grid.SetTileTag(9, 9, 0);

	alm->SpendActionPoints(1);
	TestNotEqual(TEXT("AP changes hash"), controller.GetStateHash(), base);
	return true;
}

BATTLE_HISTORY_TEST(RewindDropsLaterRecordsTest)

bool RewindDropsLaterRecordsTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());

	FBattleHistory history;
	history.Capture(controller);
	controller.EndTurn();
	history.Capture(controller);
	controller.EndTurn();
	history.Capture(controller);
	TestEqual(TEXT("three records"), history.GetCount(), 3);
	TestEqual(TEXT("turn of record 2"), history.GetRecord(2).turn, 2);
	TestEqual(TEXT("team of record 1"), history.GetRecord(1).team, ETeams::Enemy);

	TestTrue(TEXT("rewind succeeds"), history.RewindTo(controller, 0));
	TestEqual(TEXT("later records dropped"), history.GetCount(), 1);
	TestEqual(TEXT("state is record 0"), controller.GetStateHash(), history.GetRecord(0).hash);
	TestEqual(TEXT("turn 0"), controller.GetTurnNumber(), 0);
	TestEqual(TEXT("FindByHash"), history.FindByHash(controller.GetStateHash()), 0);
	TestEqual(TEXT("FindByHash unknown"), history.FindByHash(12345), -1);
	TestFalse(TEXT("rewind to a dropped record fails"), history.RewindTo(controller, 1));
	return true;
}

BATTLE_HISTORY_TEST(TruncateReleasesPoolTest)

bool TruncateReleasesPoolTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");

	FBattleHistory history;
	history.Capture(controller);
	const int32 blobsAfterFirst = history.GetPoolBlobCount();
	const size_t memoryAfterFirst = history.GetMemoryUsage();
	for (int32 xp = 1; xp <= 10; ++xp)
	{
		alm->SetAttribute("XP", xp); // a new attribute blob per capture
		history.Capture(controller);
	}
	TestEqual(TEXT("one new blob per changed attribute map"), history.GetPoolBlobCount(), blobsAfterFirst + 10);
	TestGreaterThan(TEXT("memory grew"), history.GetMemoryUsage(), memoryAfterFirst);

	history.Truncate(1);
	TestEqual(TEXT("one record left"), history.GetCount(), 1);
	TestEqual(TEXT("unused blobs released"), history.GetPoolBlobCount(), blobsAfterFirst);
	TestTrue(TEXT("record 0 still restores"), history.Restore(controller, 0));
	TestEqual(TEXT("XP gone"), alm->HasAttribute("XP"), false);

	history.Clear();
	TestEqual(TEXT("cleared records"), history.GetCount(), 0);
	TestEqual(TEXT("cleared pool"), history.GetPoolBlobCount(), 0);
	return true;
}

BATTLE_HISTORY_TEST(RecordCapDropsOldestTest)

bool RecordCapDropsOldestTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());

	FBattleHistory history(2);
	history.Capture(controller);
	controller.EndTurn();
	const uint64 second = controller.GetStateHash();
	history.Capture(controller);
	controller.EndTurn();
	TestEqual(TEXT("index stays within the cap"), history.Capture(controller), 1);
	TestEqual(TEXT("capped count"), history.GetCount(), 2);
	TestEqual(TEXT("oldest dropped"), history.GetRecord(0).hash, second);
	TestTrue(TEXT("new oldest restores"), history.Restore(controller, 0));
	TestEqual(TEXT("turn 1"), controller.GetTurnNumber(), 1);
	return true;
}

BATTLE_HISTORY_TEST(PoolDeduplicatesUnchangedDataTest)

bool PoolDeduplicatesUnchangedDataTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* brigand = FindByName(controller, "brigand");

	FBattleHistory history;
	history.Capture(controller);
	const int32 blobs = history.GetPoolBlobCount();
	// tiles + 4 profiles (names differ) + 1 shared attribute map + 1 shared weapon list
	TestEqual(TEXT("blobs after first capture"), blobs, 7);

	for (int32 i = 0; i < 100; ++i)
	{
		if (i % 5 == 0)
		{
			brigand->ReceiveHeal(10);
		}
		brigand->ReceiveDamage(1);
		history.Capture(controller);
	}
	TestEqual(TEXT("101 records"), history.GetCount(), 101);
	TestEqual(TEXT("HP-only changes add no blob"), history.GetPoolBlobCount(), blobs);
	return true;
}

BATTLE_HISTORY_TEST(RecordSizeBudgetTest)

bool RecordSizeBudgetTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid(20, 20);
	FBattleController controller(&grid);
	FBattleController::FBattleStartData data;
	for (int32 i = 0; i < 10; ++i)
	{
		data.units.push_back(MakeUnit("p" + std::to_string(i), ETeams::Player, {i, 0}));
		data.units.push_back(MakeUnit("e" + std::to_string(i), ETeams::Enemy, {i, 19}));
	}
	TestTrue(TEXT("battle started"), controller.StartBattle(data));
	for (FBaseUnit* unit : LiveUnits(controller))
	{
		if (unit->GetUnitId() % 2 == 0)
		{
			unit->AddStatusEffect(kStunType);
		}
	}

	FBattleHistory history;
	history.Capture(controller);
	const size_t recordBytes = history.GetRecord(0).bytes.size();
	TestTrue(TEXT("20-unit record under 300 bytes"), recordBytes < 300);

	const size_t before = history.GetMemoryUsage();
	controller.EndTurn();
	history.Capture(controller);
	TestTrue(TEXT("a second record costs under 400 bytes"), history.GetMemoryUsage() - before < 400);
	return true;
}

BATTLE_HISTORY_TEST(UnitSpawnedAfterRecordIsRemovedTest)

bool UnitSpawnedAfterRecordIsRemovedTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* celica = FindByName(controller, "celica");

	FBattleHistory history;
	history.Capture(controller);
	FBaseUnit* reinforcement = TestsHelper::SpawnUnit(controller, ETeams::Enemy, {5, 5});
	TestNotNull(TEXT("reinforcement spawned"), reinforcement);
	TestEqual(TEXT("five units"), static_cast<int32>(LiveUnits(controller).size()), 5);

	TestTrue(TEXT("restore succeeds"), history.Restore(controller, 0));
	TestEqual(TEXT("four units"), static_cast<int32>(LiveUnits(controller).size()), 4);
	TestNull(TEXT("its tile is free"), controller.GetQueryController()->GetUnitAt({5, 5}));
	TestTrue(TEXT("kept pointer still valid"), FindByName(controller, "celica") == celica);
	TestEqual(TEXT("hash matches"), controller.GetStateHash(), history.GetRecord(0).hash);

	FBaseUnit* again = TestsHelper::SpawnUnit(controller, ETeams::Enemy, {5, 5});
	TestEqual(TEXT("next id restored"), again->GetUnitId(), 4u);
	return true;
}

BATTLE_HISTORY_TEST(DestroyedUnitIsRecreatedTest)

bool DestroyedUnitIsRecreatedTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FindByName(controller, "archer")->ReceiveDamage(3);

	FBattleHistory history;
	history.Capture(controller);
	std::vector<uint32> ids;
	for (FBaseUnit* unit : LiveUnits(controller))
	{
		ids.push_back(unit->GetUnitId());
	}

	// A new battle destroys every unit of the old one.
	FBattleController::FBattleStartData other;
	other.units.push_back(MakeUnit("stranger", ETeams::Player, {8, 8}));
	other.units.push_back(MakeUnit("foe", ETeams::Enemy, {9, 9}));
	controller.StartBattle(other);

	TestTrue(TEXT("restore succeeds"), history.Restore(controller, 0));
	TestEqual(TEXT("hash matches"), controller.GetStateHash(), history.GetRecord(0).hash);
	std::vector<uint32> restoredIds;
	for (FBaseUnit* unit : LiveUnits(controller))
	{
		restoredIds.push_back(unit->GetUnitId());
	}
	TestTrue(TEXT("same ids in the same order"), restoredIds == ids);
	FBaseUnit* archer = FindByName(controller, "archer");
	TestNotNull(TEXT("archer recreated"), archer);
	TestNull(TEXT("stranger gone"), FindByName(controller, "stranger"));
	TestEqual(TEXT("archer health"), archer->GetHealth(), 7);
	TestTrue(TEXT("archer on its tile"), controller.GetQueryController()->GetUnitAt({6, 2}) == archer);
	TestEqual(TEXT("archer bow"), archer->GetWeapons()[1].id, FName("bow"));

	// The recreated unit is wired to the controller events again.
	int32 damaged = 0;
	controller.OnUnitDamaged = [&](const FBattleDamageEvent&) { ++damaged; };
	archer->ReceiveDamage(1);
	TestEqual(TEXT("OnUnitDamaged fires for a recreated unit"), damaged, 1);
	return true;
}

BATTLE_HISTORY_TEST(DeadUnitStateRestoredTest)

bool DeadUnitStateRestoredTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* brigand = FindByName(controller, "brigand");

	FBattleHistory history;
	history.Capture(controller); // brigand alive
	brigand->ReceiveDamage(100);
	TestNull(TEXT("dead brigand left its tile"), controller.GetQueryController()->GetUnitAt({6, 1}));
	history.Capture(controller); // brigand dead

	TestTrue(TEXT("restore alive"), history.Restore(controller, 0));
	TestTrue(TEXT("brigand alive"), brigand->IsAlive());
	TestTrue(TEXT("brigand back on its tile"), controller.GetQueryController()->GetUnitAt({6, 1}) == brigand);

	TestTrue(TEXT("restore dead"), history.Restore(controller, 1));
	TestFalse(TEXT("brigand dead"), brigand->IsAlive());
	TestNull(TEXT("tile free again"), controller.GetQueryController()->GetUnitAt({6, 1}));
	TestEqual(TEXT("hash of the dead state"), controller.GetStateHash(), history.GetRecord(1).hash);
	return true;
}

BATTLE_HISTORY_TEST(StatusTicksRestoredTest)

bool StatusTicksRestoredTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");
	alm->AddStatusEffect(kStunType);
	alm->ResetTurnStats();
	alm->ResetTurnStats();
	TestEqual(TEXT("two ticks"), alm->GetStatusEffect(kStunType)->GetTicksApplied(), 2);

	FBattleHistory history;
	history.Capture(controller);
	alm->ResetTurnStats();
	TestTrue(TEXT("restore"), history.Restore(controller, 0));
	TestEqual(TEXT("ticks back to two"), alm->GetStatusEffect(kStunType)->GetTicksApplied(), 2);
	TestEqual(TEXT("AP drained state kept"), alm->GetActionPoints(), 0);
	return true;
}

BATTLE_HISTORY_TEST(ClientStatusEffectRestoredTest)

bool ClientStatusEffectRestoredTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");
	const FBaseStatusEffect* poison = alm->AddStatusEffect(std::make_unique<FPoisonStatus>(alm));
	alm->ResetTurnStats();

	FBattleHistory history;
	history.Capture(controller);

	// Still present: the unit's own object is kept, no factory needed.
	TestTrue(TEXT("restore with the effect present"), history.Restore(controller, 0));
	TestTrue(TEXT("same effect object kept"), alm->GetStatusEffect(kPoisonType) == poison);

	// Gone and no factory: refused, nothing changes.
	alm->RemoveStatusEffect(kPoisonType);
	controller.MoveUnit(alm, {2, 1});
	const uint64 before = controller.GetStateHash();
	TestFalse(TEXT("restore without a factory fails"), history.Restore(controller, 0));
	TestEqual(TEXT("nothing changed"), controller.GetStateHash(), before);
	TestTrue(TEXT("alm not moved back"), grid.GetUnitPosition(alm) == FGrid::FGridCoordinate(2, 1));

	// Factory returning a wrong effect: refused too.
	controller.OnRestoreStatusEffect = [](FBaseUnit& unit, uint8, uint32)
	{
		return std::make_unique<FStatusEffect>(&unit, 7);
	};
	TestFalse(TEXT("wrong type from the factory fails"), history.Restore(controller, 0));
	TestEqual(TEXT("still nothing changed"), controller.GetStateHash(), before);

	int32 factoryCalls = 0;
	controller.OnRestoreStatusEffect = [&](FBaseUnit& unit, uint8 type, uint32 ticks) -> std::unique_ptr<FBaseStatusEffect>
	{
		++factoryCalls;
		TestEqual(TEXT("factory type"), type, kPoisonType);
		TestEqual(TEXT("factory ticks"), ticks, 1u);
		return std::make_unique<FPoisonStatus>(&unit);
	};
	TestTrue(TEXT("restore with a factory"), history.Restore(controller, 0));
	TestEqual(TEXT("factory called once"), factoryCalls, 1);
	const FBaseStatusEffect* rebuilt = alm->GetStatusEffect(kPoisonType);
	TestNotNull(TEXT("poison rebuilt"), rebuilt);
	TestTrue(TEXT("client class"), dynamic_cast<const FPoisonStatus*>(rebuilt) != nullptr);
	TestEqual(TEXT("ticks restored"), rebuilt->GetTicksApplied(), 1);
	TestEqual(TEXT("hash matches"), controller.GetStateHash(), history.GetRecord(0).hash);
	return true;
}

BATTLE_HISTORY_TEST(RejectedRestoreChangesNothingTest)

bool RejectedRestoreChangesNothingTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");

	FBattleHistory history;
	history.Capture(controller);
	controller.MoveUnit(alm, {2, 1});
	const uint64 moved = controller.GetStateHash();

	TestFalse(TEXT("negative index"), history.Restore(controller, -1));
	TestFalse(TEXT("index past the end"), history.Restore(controller, 1));
	TestEqual(TEXT("bad index record is empty"), static_cast<int32>(history.GetRecord(5).bytes.size()), 0);

	FGrid small = TestsHelper::CreateTestGrid(5, 5);
	FBattleController other(&small);
	TestFalse(TEXT("grid size mismatch"), history.Restore(other, 0));

	bool insideMove = false;
	controller.OnUnitMoved = [&](const FBattleMoveEvent&) { insideMove = history.Restore(controller, 0); };
	controller.MoveUnit(alm, {2, 2});
	TestFalse(TEXT("refused inside an event"), insideMove);
	controller.OnUnitMoved = nullptr;

	bool insideHook = true;
	controller.OnResolveAttack = [&](FBaseUnit&, FBaseUnit&, const FWeaponDef&)
	{
		insideHook = history.Restore(controller, 0);
		return FAttackResult{};
	};
	controller.PreviewAttack(alm, FindByName(controller, "brigand"));
	TestFalse(TEXT("refused inside OnResolveAttack"), insideHook);
	controller.OnResolveAttack = nullptr;

	TestTrue(TEXT("alm still at (2,2)"), grid.GetUnitPosition(alm) == FGrid::FGridCoordinate(2, 2));
	TestNotEqual(TEXT("state is not the record"), controller.GetStateHash(), history.GetRecord(0).hash);
	TestNotEqual(TEXT("moved again"), controller.GetStateHash(), moved);
	TestTrue(TEXT("restore outside callbacks works"), history.Restore(controller, 0));

	FBattleController noGrid(nullptr);
	TestEqual(TEXT("no grid: hash 0"), noGrid.GetStateHash(), static_cast<uint64>(0));
	TestEqual(TEXT("no grid: capture fails"), history.Capture(noGrid), -1);
	return true;
}

BATTLE_HISTORY_TEST(ClientBlobRoundTripTest)

bool ClientBlobRoundTripTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());

	FBattleHistory history;
	const std::vector<uint8> luaState = {0xde, 0xad, 0xbe, 0xef, 0x00, 0x01};
	history.Capture(controller, luaState);
	history.Capture(controller);

	std::vector<uint8> out = {9, 9};
	TestTrue(TEXT("restore 0"), history.Restore(controller, 0, &out));
	TestTrue(TEXT("client blob returned"), out == luaState);
	TestTrue(TEXT("restore 1"), history.Restore(controller, 1, &out));
	TestTrue(TEXT("no blob: empty"), out.empty());
	return true;
}

BATTLE_HISTORY_TEST(RestoreFiresOnlyStateRestoredTest)

bool RestoreFiresOnlyStateRestoredTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* alm = FindByName(controller, "alm");

	FBattleHistory history;
	controller.EndTurn();
	controller.EndTurn();
	controller.EndTurn(); // turn 3, Player again
	history.Capture(controller);
	controller.MoveUnit(alm, {2, 1});
	alm->AddStatusEffect(kStunType);
	FindByName(controller, "brigand")->ReceiveDamage(100);

	int32 otherEvents = 0;
	int32 restored = 0;
	int32 restoredTurn = -1;
	ETeams restoredTeam = ETeams::Null;
	controller.OnUnitMoved = [&](const FBattleMoveEvent&) { ++otherEvents; };
	controller.OnUnitSpawned = [&](FBaseUnit*, const FGrid::FGridCoordinate&) { ++otherEvents; };
	controller.OnUnitHealed = [&](const FBattleHealedEvent&) { ++otherEvents; };
	controller.OnStatusRemoved = [&](const FBaseUnit*, uint8) { ++otherEvents; };
	controller.OnStatusAdded = [&](const FBaseUnit*, uint8) { ++otherEvents; };
	controller.OnTurnStarted = [&](ETeams) { ++otherEvents; };
	controller.OnStateRestored = [&](int32 turn, ETeams team)
	{
		++restored;
		restoredTurn = turn;
		restoredTeam = team;
	};

	TestTrue(TEXT("restore"), history.Restore(controller, 0));
	TestEqual(TEXT("no per-unit or turn events"), otherEvents, 0);
	TestEqual(TEXT("OnStateRestored once"), restored, 1);
	TestEqual(TEXT("restored turn"), restoredTurn, 3);
	TestEqual(TEXT("restored team"), restoredTeam, ETeams::Player);
	return true;
}

BATTLE_HISTORY_TEST(ReplayAfterRewindMatchesTest)

bool ReplayAfterRewindMatchesTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());

	FBattleHistory history;
	controller.OnTurnStarted = [&](ETeams) { history.Capture(controller); };
	history.Capture(controller); // turn 0

	// Deterministic play: every unit of the team steps one tile toward the middle, then the phase ends.
	auto playPhase = [&]()
	{
		const FBattleQueries* query = controller.GetQueryController();
		std::vector<FBaseUnit*> units;
		query->GetUnitsForCurrentTeam(units);
		for (FBaseUnit* unit : units)
		{
			FGrid::FGridCoordinate p = grid.GetUnitPosition(unit);
			p.x += unit->GetTeam() == ETeams::Player ? 1 : -1;
			controller.MoveUnit(unit, p);
		}
		controller.EndTurn();
	};

	for (int32 phase = 0; phase < 3; ++phase)
	{
		playPhase();
	}
	TestEqual(TEXT("four records (turn 0..3)"), history.GetCount(), 4);
	const uint64 originalLast = history.GetRecord(3).hash;

	TestTrue(TEXT("rewind to turn 0"), history.RewindTo(controller, 0));
	for (int32 phase = 0; phase < 3; ++phase)
	{
		playPhase();
	}
	TestEqual(TEXT("replayed four records"), history.GetCount(), 4);
	TestEqual(TEXT("replay reaches the same state"), history.GetRecord(3).hash, originalLast);
	TestEqual(TEXT("controller agrees"), controller.GetStateHash(), originalLast);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Turn replay determinism: the same record, played with the same actions, must give the same turn result every time.
// ---------------------------------------------------------------------------------------------------------------------
namespace
{
	// Everything observable a turn produces: one entry per event, in order.
	struct FTurnLog
	{
		std::vector<int64> events;

		bool operator==(const FTurnLog& other) const { return events == other.events; }
	};

	// Wires a deterministic attack hook (damage = weapon damage + attacker STR, crit on even target HP) and logs
	// attacks, damage, deaths, status ticks, turn starts and the winner.
	void WireTurnLogging(FBattleController& controller, FTurnLog& log)
	{
		controller.OnResolveAttack = [](FBaseUnit& attacker, FBaseUnit& target, const FWeaponDef& weapon)
		{
			FAttackResult result;
			result.damage = weapon.baseDamage + attacker.GetAttribute("STR");
			result.critical = target.GetHealth() % 2 == 0;
			result.hit = true;
			return result;
		};
		controller.OnUnitDidAttacked = [&log](const FBattleAttackEvent& e)
		{
			log.events.insert(log.events.end(),
			                  {1, e.Attacker->GetUnitId(), e.Target->GetUnitId(), e.Damage, e.Critical ? 1 : 0});
		};
		controller.OnUnitDamaged = [&log](const FBattleDamageEvent& e)
		{
			log.events.insert(log.events.end(), {2, e.Target->GetUnitId(), e.Target->GetHealth()});
		};
		controller.OnUnitDied = [&log](const FBaseUnit* unit) { log.events.insert(log.events.end(), {3, unit->GetUnitId()}); };
		controller.OnStatusTriggered = [&log](const FBaseUnit* unit, uint8 type)
		{
			log.events.insert(log.events.end(), {4, unit->GetUnitId(), type});
		};
		controller.OnTurnStarted = [&log](ETeams team) { log.events.insert(log.events.end(), {5, static_cast<int64>(team)}); };
		controller.OnWinnerDeclared = [&log](ETeams team) { log.events.insert(log.events.end(), {6, static_cast<int64>(team)}); };
	}

	// Scripted player and enemy actions. Units are looked up by name every time, so the script works on any
	// controller holding the battle (including one where the units were recreated by a restore).
	void PlayPhases(FBattleController& controller, int32 phases)
	{
		auto act = [&](const FName& name, int32 weapon, FGrid::FGridCoordinate step, const FName& targetName)
		{
			FBaseUnit* unit = FindByName(controller, name);
			FBaseUnit* target = FindByName(controller, targetName);
			if (!unit)
			{
				return;
			}
			unit->EquipWeapon(weapon);
			controller.MoveUnit(unit, step);
			if (target)
			{
				controller.AttackUnitWithWeapon(unit, target);
			}
			controller.WaitUnit(unit);
		};

		for (int32 phase = 0; phase < phases; ++phase)
		{
			switch (controller.GetQueryController()->GetCurrentTeam())
			{
			case ETeams::Player: // alm closes in with the sword, celica shoots with the bow
				act("alm", 0, {5, 1}, "brigand");
				act("celica", 1, {3, 2}, "archer");
				break;
			case ETeams::Enemy: // the brigand hits back, the archer (stunned) cannot act
				act("brigand", 0, {6, 1}, "alm");
				act("archer", 1, {6, 2}, "celica");
				break;
			default: // Neutral: no units
				break;
			}
			controller.EndTurn();
		}
	}

	void PlayRounds(FBattleController& controller, int32 rounds)
	{
		PlayPhases(controller, rounds * 3);
	}

	// The battle the replay tests start from: MakeBattle plus a stun on the archer, ticked once by an empty round,
	// so the record holds a non-zero tick count (turn 3, Player phase).
	void StartReplayBattle(FBattleController& controller)
	{
		controller.StartBattle(MakeBattle());
		FindByName(controller, "archer")->AddStatusEffect(kStunType);
		controller.EndTurn();
		controller.EndTurn();
		controller.EndTurn();
	}
}

BATTLE_HISTORY_TEST(SameTurnReplayedManyTimesTest)

bool SameTurnReplayedManyTimesTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	StartReplayBattle(controller);
	FTurnLog log;
	WireTurnLogging(controller, log);

	FBattleHistory history;
	history.Capture(controller);
	const uint64 start = history.GetRecord(0).hash;

	PlayRounds(controller, 2);
	const FTurnLog firstLog = log;
	const uint64 firstResult = controller.GetStateHash();
	TestTrue(TEXT("the turns did something"), firstResult != start);
	TestTrue(TEXT("attacks were logged"), std::ranges::count(firstLog.events, 1) > 0);
	TestNull(TEXT("brigand died in round two"), FindByName(controller, "brigand"));

	for (int32 run = 0; run < 10; ++run)
	{
		log.events.clear();
		TestTrue(TEXT("restore the same record"), history.Restore(controller, 0));
		TestEqual(TEXT("restored state is the record"), controller.GetStateHash(), start);
		PlayRounds(controller, 2);
		TestEqual(TEXT("same turn result hash"), controller.GetStateHash(), firstResult);
		TestTrue(TEXT("same events in the same order"), log == firstLog);
	}
	TestEqual(TEXT("record untouched by the replays"), history.GetRecord(0).hash, start);

	// The same check from a record taken in the middle of a round (Enemy phase).
	TestTrue(TEXT("back to the start"), history.Restore(controller, 0));
	PlayPhases(controller, 1);
	const int32 enemyPhase = history.Capture(controller);
	TestEqual(TEXT("record taken in the Enemy phase"), history.GetRecord(enemyPhase).team, ETeams::Enemy);
	log.events.clear();
	PlayPhases(controller, 4);
	const FTurnLog enemyLog = log;
	const uint64 enemyResult = controller.GetStateHash();
	for (int32 run = 0; run < 10; ++run)
	{
		log.events.clear();
		TestTrue(TEXT("restore the Enemy-phase record"), history.Restore(controller, enemyPhase));
		PlayPhases(controller, 4);
		TestEqual(TEXT("same result from the Enemy phase"), controller.GetStateHash(), enemyResult);
		TestTrue(TEXT("same events from the Enemy phase"), log == enemyLog);
	}
	return true;
}

BATTLE_HISTORY_TEST(SameTurnInFreshControllerMatchesTest)

bool SameTurnInFreshControllerMatchesTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	StartReplayBattle(controller);
	FTurnLog log;
	WireTurnLogging(controller, log);

	FBattleHistory history;
	history.Capture(controller);
	PlayRounds(controller, 2);
	const uint64 result = controller.GetStateHash();

	// The same record in brand-new controllers: every unit is recreated, the turn must still play out the same.
	for (int32 run = 0; run < 3; ++run)
	{
		FGrid otherGrid = TestsHelper::CreateTestGrid();
		FBattleController other(&otherGrid);
		FTurnLog otherLog;
		WireTurnLogging(other, otherLog);
		TestTrue(TEXT("restore into a fresh controller"), history.Restore(other, 0));
		TestEqual(TEXT("fresh controller holds the record"), other.GetStateHash(), history.GetRecord(0).hash);
		PlayRounds(other, 2);
		TestEqual(TEXT("same turn result in a fresh controller"), other.GetStateHash(), result);
		TestTrue(TEXT("same events in a fresh controller"), otherLog == log);
	}
	return true;
}

BATTLE_HISTORY_TEST(RepeatedRestoresAreStableTest)

bool RepeatedRestoresAreStableTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	StartReplayBattle(controller);
	FTurnLog log;
	WireTurnLogging(controller, log);

	FBattleHistory history;
	history.Capture(controller);
	PlayPhases(controller, 1);
	history.Capture(controller); // Enemy phase
	PlayPhases(controller, 4);
	history.Capture(controller); // Neutral phase, next round
	const int32 blobs = history.GetPoolBlobCount();
	TestEqual(TEXT("record 1 is an Enemy phase"), history.GetRecord(1).team, ETeams::Enemy);
	TestEqual(TEXT("record 2 is a Neutral phase"), history.GetRecord(2).team, ETeams::Neutral);

	// Jump between the records in any order, many times: each restore lands exactly on its record, and capturing
	// right after it produces the very same bytes without adding anything to the pool.
	const int32 order[] = {2, 0, 2, 1, 2, 2, 0, 0, 1, 2, 1, 0};
	for (int32 index : order)
	{
		TestTrue(TEXT("restore"), history.Restore(controller, index));
		TestEqual(TEXT("hash is the record's"), controller.GetStateHash(), history.GetRecord(index).hash);
		TestEqual(TEXT("turn is the record's"), controller.GetTurnNumber(), history.GetRecord(index).turn);
		TestEqual(TEXT("team is the record's"), controller.GetQueryController()->GetCurrentTeam(),
		          history.GetRecord(index).team);

		const int32 copy = history.Capture(controller);
		TestTrue(TEXT("recapture gives the same bytes"), history.GetRecord(copy).bytes == history.GetRecord(index).bytes);
		history.Truncate(3);
		TestEqual(TEXT("pool unchanged"), history.GetPoolBlobCount(), blobs);
	}

	// Restoring the same record twice in a row is the same as restoring it once.
	history.Restore(controller, 1);
	const uint64 once = controller.GetStateHash();
	history.Restore(controller, 1);
	TestEqual(TEXT("restore is idempotent"), controller.GetStateHash(), once);
	return true;
}

// ---- Line of fire (DLL feature 13): the sight flag is part of the tile layer ----

BATTLE_HISTORY_TEST(TileSightFlagRestoreTest)

bool TileSightFlagRestoreTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	grid.SetTileBlocksSight(3, 3, true);

	FBattleHistory history;
	history.Capture(controller);
	const uint64 base = controller.GetStateHash();

	grid.SetTileBlocksSight(3, 3, false);
	grid.SetTileBlocksSight(7, 7, true);
	TestNotEqual(TEXT("the sight flag changes the hash"), controller.GetStateHash(), base);

	TestTrue(TEXT("restore succeeds"), history.Restore(controller, 0));
	TestTrue(TEXT("(3,3) blocks sight again"), grid.BlocksSight(3, 3));
	TestFalse(TEXT("(7,7) does not"), grid.BlocksSight(7, 7));
	TestEqual(TEXT("hash back to the record"), controller.GetStateHash(), base);
	return true;
}

BATTLE_HISTORY_TEST(WithdrawnUnitRestoreTest)

bool WithdrawnUnitRestoreTest::RunTest(const FString& Parameters)
{
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* celica = FindByName(controller, "celica");
	const int32 health = celica->GetHealth();

	FBattleHistory history;
	history.Capture(controller); // 0: celica on (1,2)
	const uint64 before = controller.GetStateHash();
	TestTrue(TEXT("withdraw"), controller.WithdrawUnit(celica));
	TestNotEqual(TEXT("withdrawing changes the hash"), controller.GetStateHash(), before);
	history.Capture(controller); // 1: celica gone
	const uint64 after = controller.GetStateHash();

	TestTrue(TEXT("restore the record before"), history.Restore(controller, 0));
	celica = FindByName(controller, "celica");
	TestNotNull(TEXT("celica is a live unit again"), celica);
	if (!celica)
	{
		return false;
	}
	TestFalse(TEXT("not withdrawn"), celica->IsWithdrawn());
	TestTrue(TEXT("on her tile"), grid.TryGetTile(1, 2)->unit == celica);
	TestEqual(TEXT("same health"), celica->GetHealth(), health);
	TestEqual(TEXT("hash back to the record"), controller.GetStateHash(), before);
	TestTrue(TEXT("she can withdraw again"), controller.WithdrawUnit(celica));

	TestTrue(TEXT("restore the record after"), history.Restore(controller, 1));
	TestNull(TEXT("forward: not a live unit"), FindByName(controller, "celica"));
	TestNull(TEXT("her tile is free"), grid.TryGetTile(1, 2)->unit);
	TestEqual(TEXT("hash of the record after"), controller.GetStateHash(), after);
	TestFalse(TEXT("no winner: the team only withdrew one unit"), controller.GetQueryController()->HasWinner());
	return true;
}

BATTLE_HISTORY_TEST(WithdrawnUnitKeepsRecordOnlyPositionTest)

bool WithdrawnUnitKeepsRecordOnlyPositionTest::RunTest(const FString& Parameters)
{
	// A withdrawn unit has a position record but no tile: the "record only" case of the grid restore.
	FGrid grid = TestsHelper::CreateTestGrid();
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	FBaseUnit* celica = FindByName(controller, "celica");
	FGrid::FGridCoordinate position;

	FBattleHistory history;
	history.Capture(controller); // 0: on the tile
	TestTrue(TEXT("she withdraws"), controller.WithdrawUnit(celica));
	TestNull(TEXT("her tile is free"), grid.TryGetTile(1, 2)->unit);
	TestTrue(TEXT("the record stays"), grid.TryGetRecordedPosition(celica, position));
	history.Capture(controller); // 1: record only

	TestTrue(TEXT("restore the tile record"), history.Restore(controller, 0));
	TestTrue(TEXT("she is on her tile"), grid.TryGetTile(1, 2)->unit == celica);
	TestTrue(TEXT("record kept"), grid.TryGetRecordedPosition(celica, position) && position == FGrid::FGridCoordinate(1, 2));

	TestTrue(TEXT("restore the record-only state"), history.Restore(controller, 1));
	TestNull(TEXT("her tile is free again"), grid.TryGetTile(1, 2)->unit);
	TestTrue(TEXT("record restored without a tile"),
	         grid.TryGetRecordedPosition(celica, position) && position == FGrid::FGridCoordinate(1, 2));
	TestEqual(TEXT("hash of the record"), controller.GetStateHash(), history.GetRecord(1).hash);
	return true;
}

BATTLE_HISTORY_TEST(NonSquareGridRoundTripTest)

bool NonSquareGridRoundTripTest::RunTest(const FString& Parameters)
{
	// 7x4: swapping x and y, or width and height, anywhere in the tile layer would put the values on other tiles.
	FGrid grid = TestsHelper::CreateTestGrid(7, 4);
	FBattleController controller(&grid);
	controller.StartBattle(MakeBattle());
	grid.SetTile(6, 0, 2, 11);
	grid.SetTile(0, 3, FGrid::kImpassableWeight, 22);
	grid.SetTile(3, 1, 1, 33);
	grid.SetTileBlocksSight(5, 2, true);
	grid.SetTileBlocksSight(2, 3, true);

	FBattleHistory history;
	history.Capture(controller);
	const uint64 hash = controller.GetStateHash();

	// Wipe the whole tile layer, then restore.
	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 7; ++x)
		{
			grid.SetTile(x, y, 0, 0);
			grid.SetTileBlocksSight(x, y, false);
		}
	}
	TestNotEqual(TEXT("the wipe changed the state"), controller.GetStateHash(), hash);
	TestTrue(TEXT("restore"), history.Restore(controller, 0));
	TestEqual(TEXT("hash back"), controller.GetStateHash(), hash);

	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 7; ++x)
		{
			const FGrid::FTileData* tile = grid.TryGetTile(x, y);
			int32 weight = 0;
			int32 tag = 0;
			bool blocksSight = false;
			if (x == 6 && y == 0) { weight = 2; tag = 11; }
			if (x == 0 && y == 3) { weight = FGrid::kImpassableWeight; tag = 22; }
			if (x == 3 && y == 1) { weight = 1; tag = 33; }
			if ((x == 5 && y == 2) || (x == 2 && y == 3)) { blocksSight = true; }
			const FString at = "(" + std::to_string(x) + "," + std::to_string(y) + ")";
			TestEqual(("weight " + at).c_str(), static_cast<int32>(tile->weight), weight);
			TestEqual(("tag " + at).c_str(), tile->tag, tag);
			TestTrue(("sight " + at).c_str(), tile->blocksSight == blocksSight);
		}
	}
	return true;
}
