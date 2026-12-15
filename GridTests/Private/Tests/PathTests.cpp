// GetPath (BFS, step budget), GetWeightedPath (A*, cost budget), GetWeightedDistance and search state reuse.
#include "Tests/GridTestsHelper.h"

// ---------------------------------------------------------------- Path (BFS)

GRID_TEST(Path, StepsAreFourConnected)
{
	FGrid grid = CreateGrid();
	std::vector<Coord> path;
	TestTrue(TEXT("Found"), grid.GetPath({0, 0}, {5, 7}, 20, path));
	TestEqual(TEXT("12 steps + start"), path.size(), size_t{13});
	TestTrue(TEXT("Starts at start"), !path.empty() && path.front() == Coord{0, 0});
	TestTrue(TEXT("Ends at end"), !path.empty() && path.back() == Coord{5, 7});
	TestTrue(TEXT("Only orthogonal single steps"), IsContinuousPath(path));
	TestFalse(TEXT("No tile twice"), HasDuplicates(path));
	return true;
}

GRID_TEST(Path, ExactStepBudget)
{
	FGrid grid = CreateGrid();
	std::vector<Coord> path;
	TestTrue(TEXT("3 steps with size 3"), grid.GetPath({0, 0}, {3, 0}, 3, path));
	TestFalse(TEXT("3 steps with size 2"), grid.GetPath({0, 0}, {3, 0}, 2, path));
	TestTrue(TEXT("Failed search leaves an empty path"), path.empty());
	return true;
}

GRID_TEST(Path, UnitsBlock)
{
	FGrid grid = CreateGrid();
	MakeWall(grid, 4, 3);
	std::vector<Coord> path;
	TestTrue(TEXT("Gap open"), grid.GetPath({1, 3}, {7, 3}, 50, path));

	FGridEntity unit(1);
	grid.MoveUnitToTile({4, 3}, &unit);
	TestFalse(TEXT("A unit in the gap closes it"), grid.GetPath({1, 3}, {7, 3}, 50, path));
	return true;
}

GRID_TEST(Path, OccupiedEndFails)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({6, 6}, &unit);
	std::vector<Coord> path;
	TestFalse(TEXT("Cannot path onto a unit"), grid.GetPath({5, 6}, {6, 6}, 5, path));
	return true;
}

GRID_TEST(Path, StartOnOwnUnit)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({2, 2}, &unit);
	std::vector<Coord> path;
	TestTrue(TEXT("A unit can path away from its own tile"), grid.GetPath({2, 2}, {4, 2}, 5, path));
	TestEqual(TEXT("3 tiles"), path.size(), size_t{3});
	return true;
}

GRID_TEST(Path, IgnoresWeights)
{
	// BFS counts steps only: a heavy tile is still the shortest way.
	FGrid grid = CreateGrid();
	grid.SetTileWeight(1, 0, 5);
	std::vector<Coord> path;
	TestTrue(TEXT("Two steps are enough"), grid.GetPath({0, 0}, {2, 0}, 2, path));
	TestTrue(TEXT("Through the heavy tile"), Contains(path, {1, 0}));
	return true;
}

GRID_TEST(Path, FailureClearsOutput)
{
	FGrid grid = CreateGrid();
	grid.SetTileWeight(5, 5, FGrid::kImpassableWeight);
	std::vector<Coord> path{{1, 1}, {2, 2}};
	TestFalse(TEXT("Wall target"), grid.GetPath({0, 0}, {5, 5}, 50, path));
	TestTrue(TEXT("Output cleared"), path.empty());
	return true;
}

// ---------------------------------------------------------------- WeightedPath

GRID_TEST(WeightedPath, CostMatchesWeightedDistance)
{
	FGrid grid = CreateGrid();
	grid.SetTileWeight(2, 1, 3);
	grid.SetTileWeight(2, 2, 3);
	grid.SetTileWeight(2, 3, FGrid::kImpassableWeight);
	grid.SetTileWeight(5, 5, 2);
	grid.SetTileWeight(4, 2, 1);

	std::vector<Coord> path;
	TestTrue(TEXT("Found"), grid.GetWeightedPath({0, 2}, {6, 2}, path, 100, true));
	TestTrue(TEXT("Continuous"), IsContinuousPath(path));
	TestTrue(TEXT("Ends at end"), !path.empty() && path.back() == Coord{6, 2});
	TestEqual(TEXT("Path cost == weighted distance"), PathCost(grid, path),
	          grid.GetWeightedDistance({0, 2}, {6, 2}, true));
	return true;
}

GRID_TEST(WeightedPath, CostBudget)
{
	FGrid grid = CreateGrid();
	std::vector<Coord> path;
	TestTrue(TEXT("Cost 4 fits budget 4"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 4, true));
	TestFalse(TEXT("Cost 4 does not fit budget 3"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 3, true));

	grid.SetTileWeight(2, 0, 1); // straight line now costs 5, the detour 6
	TestFalse(TEXT("Cost 5 does not fit budget 4"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 4, true));
	TestTrue(TEXT("Cost 5 fits budget 5"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 5, true));
	return true;
}

GRID_TEST(WeightedPath, UnitsBlockOnlyWhenChecked)
{
	FGrid grid = CreateGrid(5, 1);
	FGridEntity unit(1);
	grid.MoveUnitToTile({2, 0}, &unit);
	std::vector<Coord> path;
	TestFalse(TEXT("Checked: the unit blocks the only lane"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 10, true));
	TestTrue(TEXT("Unchecked: the unit is ignored"), grid.GetWeightedPath({0, 0}, {4, 0}, path, 10, false));
	TestEqual(TEXT("5 tiles"), path.size(), size_t{5});
	return true;
}

GRID_TEST(WeightedPath, NoDiagonalSteps)
{
	FGrid grid = CreateGrid();
	std::vector<Coord> path;
	TestTrue(TEXT("Found"), grid.GetWeightedPath({0, 0}, {5, 5}, path, 20, true));
	TestEqual(TEXT("10 steps + start"), path.size(), size_t{11});
	TestTrue(TEXT("Continuous"), IsContinuousPath(path));
	return true;
}

// ---------------------------------------------------------------- WeightedDistance

GRID_TEST(WeightedDistance, EnclosedTargetIsMinusOne)
{
	FGrid grid = CreateGrid();
	for (const Coord& c : {Coord{4, 5}, Coord{6, 5}, Coord{5, 4}, Coord{5, 6}})
	{
		grid.SetTileWeight(c.x, c.y, FGrid::kImpassableWeight);
	}
	TestEqual(TEXT("Walled-in tile"), grid.GetWeightedDistance({0, 0}, {5, 5}, true), -1);
	TestEqual(TEXT("Even unchecked"), grid.GetWeightedDistance({0, 0}, {5, 5}, false), -1);
	return true;
}

GRID_TEST(WeightedDistance, AllyOnDestination)
{
	FGrid grid = CreateGrid();
	FGridEntity ally = MakeEntity(1, ETeams::Player);
	grid.MoveUnitToTile({5, 5}, &ally);
	TestEqual(TEXT("Pass-through never ends on an ally"),
	          grid.GetWeightedDistance({3, 5}, {5, 5}, true, ETeams::Player), -1);
	TestEqual(TEXT("Without pass-through the unit blocks"), grid.GetWeightedDistance({3, 5}, {5, 5}, true), -1);
	TestEqual(TEXT("Unchecked ignores the unit"), grid.GetWeightedDistance({3, 5}, {5, 5}, false), 2);
	return true;
}

GRID_TEST(WeightedDistance, PassThroughOnlyForThatTeam)
{
	FGrid grid = CreateGrid(5, 1);
	FGridEntity ally = MakeEntity(1, ETeams::Player);
	grid.MoveUnitToTile({2, 0}, &ally);
	TestEqual(TEXT("Null: blocked"), grid.GetWeightedDistance({0, 0}, {4, 0}, true, ETeams::Null), -1);
	TestEqual(TEXT("Player crosses a Player unit"), grid.GetWeightedDistance({0, 0}, {4, 0}, true, ETeams::Player), 4);
	TestEqual(TEXT("Enemy cannot cross a Player unit"), grid.GetWeightedDistance({0, 0}, {4, 0}, true, ETeams::Enemy),
	          -1);
	return true;
}

// ---------------------------------------------------------------- SearchReuse

namespace
{
struct FSearchSnapshot
{
	std::vector<std::vector<Coord>> paths;
	std::vector<int32> distances;
	std::vector<size_t> areaSizes;

	bool operator==(const FSearchSnapshot&) const = default;
};

FGrid MakeSearchGrid()
{
	FGrid grid = CreateGrid(12, 12);
	MakeWall(grid, 5, 7);
	grid.SetTileWeight(2, 2, 2);
	grid.SetTileWeight(8, 3, 4);
	grid.SetTileWeight(9, 9, 1);
	return grid;
}

FSearchSnapshot RunSearches(FGrid& grid)
{
	static const Coord kPairs[][2] = {{{0, 0}, {11, 11}}, {{1, 7}, {10, 7}}, {{11, 0}, {0, 11}}, {{3, 3}, {3, 3}}};
	FSearchSnapshot snapshot;
	for (const auto& pair : kPairs)
	{
		std::vector<Coord> path;
		grid.GetPath(pair[0], pair[1], 40, path);
		snapshot.paths.push_back(path);
		grid.GetWeightedPath(pair[0], pair[1], path, 60, true);
		snapshot.paths.push_back(path);
		snapshot.distances.push_back(grid.GetWeightedDistance(pair[0], pair[1], true));
		std::vector<Coord> area;
		grid.GetWeightedNeighbours(pair[0], area, 5, true);
		snapshot.areaSizes.push_back(area.size());
	}
	return snapshot;
}
}

GRID_TEST(SearchReuse, ManySearchesGiveSameResults)
{
	// Every search shares the grid's generation counters and buffers: results must not drift between calls.
	FGrid grid = MakeSearchGrid();
	const FSearchSnapshot first = RunSearches(grid);
	bool stable = true;
	for (int i = 0; i < 1000 && stable; ++i)
	{
		stable = RunSearches(grid) == first;
	}
	TestTrue(TEXT("1000 rounds of mixed searches match the first round"), stable);

	FGrid fresh = MakeSearchGrid();
	TestTrue(TEXT("A fresh grid gives the same results"), RunSearches(fresh) == first);
	TestEqual(TEXT("Corridor reachable"), first.distances[1], 9);
	return true;
}
