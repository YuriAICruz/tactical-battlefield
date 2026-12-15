// GetNeighbours (geometric diamond) and GetWeightedNeighbours (reachable area within a cost budget).
#include "Tests/GridTestsHelper.h"

// ---------------------------------------------------------------- Neighbours

GRID_TEST(Neighbours, SizeZero)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetNeighbours({5, 5}, tiles, 0, false);
	TestTrue(TEXT("Size 0 without centre is empty"), tiles.empty());
	grid.GetNeighbours({5, 5}, tiles, 0, true);
	TestEqual(TEXT("Size 0 with centre is the centre"), tiles.size(), size_t{1});
	TestTrue(TEXT("which is (5,5)"), !tiles.empty() && tiles[0] == Coord{5, 5});
	return true;
}

GRID_TEST(Neighbours, DiamondCounts)
{
	const FGrid grid = CreateGrid(20, 20);
	std::vector<Coord> tiles;
	for (uint16_t size = 1; size <= 4; ++size)
	{
		const size_t expected = static_cast<size_t>(2 * size * (size + 1));
		grid.GetNeighbours({10, 10}, tiles, size, false);
		TestEqual(TEXT("2s(s+1) tiles without centre"), tiles.size(), expected);
		grid.GetNeighbours({10, 10}, tiles, size, true);
		TestEqual(TEXT("one more with centre"), tiles.size(), expected + 1);
	}
	return true;
}

GRID_TEST(Neighbours, EdgeAndCorner)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetNeighbours({0, 0}, tiles, 1, false);
	TestEqual(TEXT("Corner (0,0) has 2"), tiles.size(), size_t{2});
	grid.GetNeighbours({9, 9}, tiles, 1, false);
	TestEqual(TEXT("Corner (9,9) has 2"), tiles.size(), size_t{2});
	grid.GetNeighbours({0, 5}, tiles, 1, false);
	TestEqual(TEXT("Edge (0,5) has 3"), tiles.size(), size_t{3});
	grid.GetNeighbours({0, 0}, tiles, 2, false);
	TestEqual(TEXT("Corner size 2 keeps x+y<=2"), tiles.size(), size_t{5});
	return true;
}

GRID_TEST(Neighbours, DiamondShape)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetNeighbours({5, 5}, tiles, 2, false);

	bool inside = true;
	for (const Coord& c : tiles)
	{
		const int32 d = grid.GetDistance({5, 5}, c);
		inside = inside && d >= 1 && d <= 2;
	}
	TestTrue(TEXT("Every tile is 1..2 steps away"), inside);
	TestFalse(TEXT("No duplicates"), HasDuplicates(tiles));
	TestTrue(TEXT("Has (7,5)"), Contains(tiles, {7, 5}));
	TestTrue(TEXT("Has (5,3)"), Contains(tiles, {5, 3}));
	TestTrue(TEXT("Has diagonal (6,6)"), Contains(tiles, {6, 6}));
	TestFalse(TEXT("No (7,6): 3 steps"), Contains(tiles, {7, 6}));
	return true;
}

GRID_TEST(Neighbours, InvalidCoordClearsOutput)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles{{1, 1}, {2, 2}};
	grid.GetNeighbours({-1, 0}, tiles, 2, true);
	TestTrue(TEXT("Invalid centre gives an empty list"), tiles.empty());
	return true;
}

GRID_TEST(Neighbours, IgnoresWallsAndUnits)
{
	// GetNeighbours is pure geometry: walls and units are listed too (callers filter).
	FGrid grid = CreateGrid();
	grid.SetTileWeight(6, 5, FGrid::kImpassableWeight);
	FGridEntity unit(1);
	grid.MoveUnitToTile({4, 5}, &unit);

	std::vector<Coord> tiles;
	grid.GetNeighbours({5, 5}, tiles, 1, false);
	TestEqual(TEXT("Still 4 neighbours"), tiles.size(), size_t{4});
	TestTrue(TEXT("Wall listed"), Contains(tiles, {6, 5}));
	TestTrue(TEXT("Unit tile listed"), Contains(tiles, {4, 5}));
	return true;
}

// ---------------------------------------------------------------- WeightedNeighbours

GRID_TEST(WeightedNeighbours, OpenGridMatchesDiamond)
{
	const FGrid grid = CreateGrid(20, 20);
	std::vector<Coord> tiles;
	grid.GetWeightedNeighbours({10, 10}, tiles, 3, true);
	TestEqual(TEXT("1 + 2*3*4 tiles (start included)"), tiles.size(), size_t{25});
	TestFalse(TEXT("No duplicates"), HasDuplicates(tiles));
	TestTrue(TEXT("Start included"), Contains(tiles, {10, 10}));
	return true;
}

GRID_TEST(WeightedNeighbours, AllyIsCrossedNotStoppedOn)
{
	FGrid grid = CreateGrid();
	FGridEntity ally = MakeEntity(1, ETeams::Player);
	grid.MoveUnitToTile({5, 5}, &ally);

	std::vector<Coord> tiles;
	grid.GetWeightedNeighbours({4, 5}, tiles, 2, true, ETeams::Player);
	TestTrue(TEXT("Tile behind the ally is reached"), Contains(tiles, {6, 5}));
	TestFalse(TEXT("The ally's tile is not a stop"), Contains(tiles, {5, 5}));

	grid.GetWeightedNeighbours({4, 5}, tiles, 2, true, ETeams::Null);
	TestFalse(TEXT("Without pass-through the ally blocks"), Contains(tiles, {6, 5}));
	return true;
}

GRID_TEST(WeightedNeighbours, EnemyBlocksEvenWithPassThrough)
{
	FGrid grid = CreateGrid();
	FGridEntity enemy = MakeEntity(1, ETeams::Enemy);
	grid.MoveUnitToTile({5, 5}, &enemy);

	std::vector<Coord> tiles;
	grid.GetWeightedNeighbours({4, 5}, tiles, 2, true, ETeams::Player);
	TestFalse(TEXT("Enemy tile not reached"), Contains(tiles, {5, 5}));
	TestFalse(TEXT("Tile behind the enemy not reached"), Contains(tiles, {6, 5}));
	return true;
}

GRID_TEST(WeightedNeighbours, UncheckedIgnoresUnitsNotWalls)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({5, 5}, &unit);
	grid.SetTileWeight(3, 5, FGrid::kImpassableWeight);

	std::vector<Coord> tiles;
	grid.GetWeightedNeighbours({4, 5}, tiles, 1, false);
	TestEqual(TEXT("Start + 3 open sides"), tiles.size(), size_t{4});
	TestTrue(TEXT("Unit tile reached"), Contains(tiles, {5, 5}));
	TestFalse(TEXT("Wall not reached"), Contains(tiles, {3, 5}));
	return true;
}

GRID_TEST(WeightedNeighbours, StartOnOwnUnitIsIncluded)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({2, 2}, &unit);

	std::vector<Coord> tiles;
	grid.GetWeightedNeighbours({2, 2}, tiles, 1, true);
	TestEqual(TEXT("Start + 4 sides"), tiles.size(), size_t{5});
	TestTrue(TEXT("The unit's own tile is listed"), Contains(tiles, {2, 2}));
	return true;
}

GRID_TEST(WeightedNeighbours, InvalidCoordClearsOutput)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles{{1, 1}};
	grid.GetWeightedNeighbours({-1, -1}, tiles, 3, true);
	TestTrue(TEXT("Empty"), tiles.empty());
	return true;
}
