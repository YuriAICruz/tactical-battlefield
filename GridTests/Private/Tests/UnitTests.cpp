// Unit placement (MoveUnitToTile, GetUnitPosition, GetUnitsOnArea, ClearUnits), the position record, teams and
// FGridEntity.
#include "Tests/GridTestsHelper.h"

// ---------------------------------------------------------------- Units

GRID_TEST(Units, ForgetUnitDropsTileAndRecord)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({1, 1}, &unit);
	grid.ForgetUnit(&unit);
	FGrid::FGridCoordinate where;
	TestFalse(TEXT("Tile free"), grid.IsBlocked(1, 1));
	TestFalse(TEXT("No record"), grid.TryGetRecordedPosition(&unit, where));
	grid.ForgetUnit(&unit);
	grid.ForgetUnit(nullptr);
	TestTrue(TEXT("Can be placed again"), grid.MoveUnitToTile({2, 2}, &unit));

	// After RemoveUnitFromTile another unit may take the old tile; forgetting the first must not evict it.
	FGridEntity other(2);
	grid.RemoveUnitFromTile(&unit);
	grid.MoveUnitToTile({2, 2}, &other);
	grid.ForgetUnit(&unit);
	TestTrue(TEXT("Other kept"), grid.TryGetTile(2, 2)->unit == &other);
	return true;
}

GRID_TEST(Units, MoveRejectsBadInput)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	FLogCapture log;
	TestFalse(TEXT("Null unit"), grid.MoveUnitToTile({1, 1}, nullptr));
	TestFalse(TEXT("Outside the grid"), grid.MoveUnitToTile({10, 0}, &unit));
	TestEqual(TEXT("Each refusal logs an error"), FLogCapture::sCalls, 2);

	grid.SetTileWeight(3, 3, FGrid::kImpassableWeight);
	TestFalse(TEXT("Impassable tile"), grid.MoveUnitToTile({3, 3}, &unit));
	TestTrue(TEXT("Nothing placed"), grid.TryGetTile(3, 3)->unit == nullptr);
	return true;
}

GRID_TEST(Units, MoveOntoOccupiedTileFails)
{
	FGrid grid = CreateGrid();
	FGridEntity a(1);
	FGridEntity b(2);
	grid.MoveUnitToTile({1, 1}, &a);
	grid.MoveUnitToTile({2, 2}, &b);
	FLogCapture log;
	TestFalse(TEXT("Tile taken"), grid.MoveUnitToTile({1, 1}, &b));
	TestTrue(TEXT("a still there"), grid.TryGetTile(1, 1)->unit == &a);
	TestTrue(TEXT("b did not move"), grid.GetUnitPosition(&b) == Coord{2, 2});
	TestTrue(TEXT("b's tile still points at b"), grid.TryGetTile(2, 2)->unit == &b);
	return true;
}

GRID_TEST(Units, MoveReleasesOldTile)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	TestTrue(TEXT("First placement"), grid.MoveUnitToTile({1, 1}, &unit));
	TestTrue(TEXT("Same tile again is fine"), grid.MoveUnitToTile({1, 1}, &unit));
	TestTrue(TEXT("Move"), grid.MoveUnitToTile({4, 2}, &unit));
	TestTrue(TEXT("Old tile empty"), grid.TryGetTile(1, 1)->unit == nullptr);
	TestFalse(TEXT("Old tile walkable"), grid.IsBlocked(1, 1));
	TestTrue(TEXT("New tile holds the unit"), grid.TryGetTile(4, 2)->unit == &unit);
	TestTrue(TEXT("Position updated"), grid.GetUnitPosition(&unit) == Coord{4, 2});
	return true;
}

GRID_TEST(Units, FrozenEntityCannotMove)
{
	FGrid grid = CreateGrid();
	FFrozenEntity frozen(1);
	FLogCapture log;
	TestFalse(TEXT("CanMove false refuses the move"), grid.MoveUnitToTile({2, 2}, &frozen));
	TestTrue(TEXT("Tile empty"), grid.TryGetTile(2, 2)->unit == nullptr);
	return true;
}

GRID_TEST(Units, SightBlockerIsWalkable)
{
	FGrid grid = CreateGrid();
	grid.SetTileBlocksSight(2, 2, true);
	FGridEntity unit(1);
	TestTrue(TEXT("A tile that only blocks sight can be stood on"), grid.MoveUnitToTile({2, 2}, &unit));
	return true;
}

GRID_TEST(Units, UnknownPositionIsMinusOne)
{
	const FGrid grid = CreateGrid();
	FGridEntity unit(1);
	FLogCapture log;
	TestTrue(TEXT("Null unit"), grid.GetUnitPosition(nullptr) == Coord{-1, -1});
	TestEqual(TEXT("Null logs nothing"), FLogCapture::sCalls, 0);
	TestTrue(TEXT("Unit never placed"), grid.GetUnitPosition(&unit) == Coord{-1, -1});
	TestEqual(TEXT("Unknown unit logs one error"), FLogCapture::sCalls, 1);
	TestTrue(TEXT("as an error"), FLogCapture::sVerbosity == ELogVerbosity::Error);
	return true;
}

GRID_TEST(Units, UnitsOnAreaTeamMasks)
{
	FGrid grid = CreateGrid();
	FGridEntity player = MakeEntity(1, ETeams::Player);
	FGridEntity enemy = MakeEntity(2, ETeams::Enemy);
	FGridEntity neutral = MakeEntity(3, ETeams::Neutral);
	grid.MoveUnitToTile({1, 1}, &player);
	grid.MoveUnitToTile({2, 1}, &enemy);
	grid.MoveUnitToTile({3, 1}, &neutral);
	const std::vector<Coord> area{{1, 1}, {2, 1}, {3, 1}, {4, 1}};

	std::vector<const FGridEntity*> found{&player};
	grid.GetUnitsOnArea(area, found, AllTeams);
	TestEqual(TEXT("AllTeams finds 3 (old content cleared)"), found.size(), size_t{3});
	TestTrue(TEXT("in area order"), found.size() == 3 && found[0] == &player && found[1] == &enemy &&
		found[2] == &neutral);

	grid.GetUnitsOnArea(area, found, ETeams::Player);
	TestTrue(TEXT("Player only"), found.size() == 1 && found[0] == &player);

	grid.GetUnitsOnArea(area, found, Invert(ETeams::Player));
	TestTrue(TEXT("Everyone but the player"), found.size() == 2 && found[0] == &enemy && found[1] == &neutral);

	grid.GetUnitsOnArea(area, found, ETeams::Null);
	TestTrue(TEXT("Null mask finds nobody"), found.empty());

	grid.GetUnitsOnArea({}, found, AllTeams);
	TestTrue(TEXT("Empty area finds nobody"), found.empty());
	return true;
}

GRID_TEST(Units, ClearUnitsKeepsTerrain)
{
	FGrid grid = CreateGrid();
	grid.SetTile(3, 3, 2, 7);
	grid.SetTileBlocksSight(4, 4, true);
	FGridEntity a(1);
	FGridEntity b(2);
	grid.MoveUnitToTile({1, 1}, &a);
	grid.MoveUnitToTile({3, 3}, &b);

	grid.ClearUnits();
	Coord position;
	TestTrue(TEXT("Tiles emptied"), grid.TryGetTile(1, 1)->unit == nullptr && grid.TryGetTile(3, 3)->unit == nullptr);
	TestFalse(TEXT("Records dropped"), grid.TryGetRecordedPosition(&a, position));
	TestEqual(TEXT("Weight kept"), grid.TryGetTile(3, 3)->weight, int8_t{2});
	TestEqual(TEXT("Tag kept"), grid.GetTileTag(3, 3), 7);
	TestTrue(TEXT("Sight flag kept"), grid.BlocksSight(4, 4));
	TestTrue(TEXT("Units can be placed again"), grid.MoveUnitToTile({5, 5}, &a));
	return true;
}

// ---------------------------------------------------------------- Record

GRID_TEST(Record, RecordOnlyLeavesTileFree)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	Coord position;
	TestTrue(TEXT("Record-only restore"), grid.RestoreUnitPosition(&unit, {3, 3}, false));
	TestTrue(TEXT("Record kept"), grid.TryGetRecordedPosition(&unit, position) && position == Coord{3, 3});
	TestTrue(TEXT("Tile does not point at the unit"), grid.TryGetTile(3, 3)->unit == nullptr);
	TestFalse(TEXT("Tile not blocked"), grid.IsBlocked(3, 3));
	TestTrue(TEXT("GetUnitPosition reads the record"), grid.GetUnitPosition(&unit) == Coord{3, 3});
	return true;
}

GRID_TEST(Record, RestoreOntoImpassableTile)
{
	// A restore brings back a saved state even if the tile became impassable after the unit arrived.
	FGrid grid = CreateGrid();
	grid.SetTileWeight(2, 2, FGrid::kImpassableWeight);
	FGridEntity unit(1);
	TestTrue(TEXT("Restore accepted"), grid.RestoreUnitPosition(&unit, {2, 2}, true));
	TestTrue(TEXT("Tile holds the unit"), grid.TryGetTile(2, 2)->unit == &unit);
	return true;
}

GRID_TEST(Record, RestoreOnOwnTileIsNoOp)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({6, 6}, &unit);
	TestTrue(TEXT("Restore to its own tile"), grid.RestoreUnitPosition(&unit, {6, 6}, true));
	TestTrue(TEXT("Still there"), grid.TryGetTile(6, 6)->unit == &unit);
	TestTrue(TEXT("Moves normally afterwards"), grid.MoveUnitToTile({7, 6}, &unit));
	TestTrue(TEXT("Old tile released"), grid.TryGetTile(6, 6)->unit == nullptr);
	return true;
}

// ---------------------------------------------------------------- Teams

GRID_TEST(Teams, HasFlagAndInvert)
{
	for (ETeams team : {ETeams::Player, ETeams::Enemy, ETeams::Neutral})
	{
		TestTrue(TEXT("AllTeams has every team"), HasFlag(AllTeams, team));
		TestFalse(TEXT("Null has no team"), HasFlag(ETeams::Null, team));
		TestFalse(TEXT("No team matches Null"), HasFlag(team, ETeams::Null));
	}
	TestFalse(TEXT("Player is not Enemy"), HasFlag(ETeams::Player, ETeams::Enemy));

	const ETeams notPlayer = Invert(ETeams::Player);
	TestTrue(TEXT("Invert(Player) has Enemy"), HasFlag(notPlayer, ETeams::Enemy));
	TestTrue(TEXT("Invert(Player) has Neutral"), HasFlag(notPlayer, ETeams::Neutral));
	TestFalse(TEXT("Invert(Player) has no Player"), HasFlag(notPlayer, ETeams::Player));
	TestTrue(TEXT("Invert(AllTeams) is Null"), Invert(AllTeams) == ETeams::Null);
	TestTrue(TEXT("Invert(Null) is AllTeams"), Invert(ETeams::Null) == AllTeams);
	return true;
}

GRID_TEST(Teams, EntityDefaults)
{
	FGridEntity plain;
	TestEqual(TEXT("Default id"), plain.GetUnitId(), 0u);
	TestTrue(TEXT("Default team Null"), plain.GetTeam() == ETeams::Null);
	TestTrue(TEXT("Can move by default"), plain.CanMove());

	FGridEntity a(7);
	FGridEntity b(7);
	a.SetTeam(ETeams::Enemy);
	TestEqual(TEXT("Id kept"), a.GetUnitId(), 7u);
	TestTrue(TEXT("Team set"), a.GetTeam() == ETeams::Enemy);
	TestTrue(TEXT("Equal to itself"), a == a);
	TestTrue(TEXT("Same id is still another entity"), a != b);
	return true;
}
