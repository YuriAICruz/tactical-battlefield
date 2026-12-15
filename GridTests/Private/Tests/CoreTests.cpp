// Construction, bounds, coordinates, tile data and plain distance of FGrid.
#include "Tests/GridTestsHelper.h"

// ---------------------------------------------------------------- Construction

GRID_TEST(Construction, DefaultGridIsEmpty)
{
	const FGrid grid;
	TestEqual(TEXT("Width"), grid.GetWidth(), 0);
	TestEqual(TEXT("Height"), grid.GetHeight(), 0);
	TestFalse(TEXT("(0,0) is not valid"), grid.IsValid(0, 0));
	TestNull(TEXT("No tile at (0,0)"), grid.TryGetTile(0, 0));
	TestTrue(TEXT("Out of the grid counts as blocked"), grid.IsBlocked(0, 0));

	std::vector<Coord> tiles{{1, 1}};
	grid.GetNeighbours({0, 0}, tiles, 1, true);
	TestTrue(TEXT("No neighbours on an empty grid"), tiles.empty());
	return true;
}

GRID_TEST(Construction, SingleTileGrid)
{
	FGrid grid = CreateGrid(1, 1);
	TestTrue(TEXT("(0,0) is valid"), grid.IsValid(0, 0));
	TestFalse(TEXT("(1,0) is not valid"), grid.IsValid(1, 0));
	TestFalse(TEXT("(0,1) is not valid"), grid.IsValid(0, 1));

	std::vector<Coord> tiles;
	grid.GetNeighbours({0, 0}, tiles, 1, false);
	TestTrue(TEXT("No neighbour around the only tile"), tiles.empty());
	grid.GetNeighbours({0, 0}, tiles, 1, true);
	TestEqual(TEXT("Only the centre"), tiles.size(), size_t{1});

	std::vector<Coord> path;
	TestTrue(TEXT("Path to itself"), grid.GetPath({0, 0}, {0, 0}, 1, path));
	TestEqual(TEXT("Path holds the start only"), path.size(), size_t{1});
	return true;
}

GRID_TEST(Construction, NonSquareGrid)
{
	const FGrid grid = CreateGrid(7, 3);
	TestEqual(TEXT("Width"), grid.GetWidth(), 7);
	TestEqual(TEXT("Height"), grid.GetHeight(), 3);
	TestTrue(TEXT("(6,2) is valid"), grid.IsValid(6, 2));
	TestFalse(TEXT("(2,6) is not valid (axes not swapped)"), grid.IsValid(2, 6));
	TestEqual(TEXT("Row-major index of (6,2)"), grid.TryGetIndex(6, 2), size_t{20});

	bool allMatch = true;
	for (int32 y = 0; y < 3; ++y)
	{
		for (int32 x = 0; x < 7; ++x)
		{
			const FGrid::FTileData* tile = grid.TryGetTile(x, y);
			allMatch = allMatch && tile != nullptr && tile->coord == Coord{x, y};
		}
	}
	TestTrue(TEXT("Every tile knows its own coordinate"), allMatch);
	return true;
}

GRID_TEST(Construction, DefaultTileValues)
{
	const FGrid grid = CreateGrid(6, 4);
	bool allDefault = true;
	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 6; ++x)
		{
			const FGrid::FTileData* tile = grid.TryGetTile(x, y);
			allDefault = allDefault && tile->weight == 0 && tile->tag == 0 && !tile->blocksSight &&
				tile->unit == nullptr && !grid.IsBlocked(x, y);
		}
	}
	TestTrue(TEXT("Weight 0, tag 0, no sight block, no unit, not blocked"), allDefault);
	TestFalse(TEXT("Line of fire is off by default"), grid.IsLineOfFireEnabled());
	return true;
}

GRID_TEST(Construction, CopyIsIndependent)
{
	FGrid original = CreateGrid(5, 5);
	original.SetTileWeight(1, 1, 3);
	FGrid copy = original;
	copy.SetTileWeight(1, 1, FGrid::kImpassableWeight);
	copy.SetTileTag(2, 2, 9);

	TestEqual(TEXT("Copy keeps the size"), copy.GetWidth(), 5);
	TestEqual(TEXT("Original weight unchanged"), original.TryGetTile(1, 1)->weight, int8_t{3});
	TestEqual(TEXT("Copy weight changed"), copy.TryGetTile(1, 1)->weight, FGrid::kImpassableWeight);
	TestEqual(TEXT("Original tag unchanged"), original.GetTileTag(2, 2), 0);

	std::vector<Coord> path;
	TestTrue(TEXT("The copy can still search"), copy.GetPath({0, 0}, {4, 4}, 8, path));
	return true;
}

// ---------------------------------------------------------------- Bounds

GRID_TEST(Bounds, CornersAreValid)
{
	const FGrid grid = CreateGrid(10, 8);
	TestTrue(TEXT("(0,0)"), grid.IsValid(0, 0));
	TestTrue(TEXT("(9,0)"), grid.IsValid(9, 0));
	TestTrue(TEXT("(0,7)"), grid.IsValid(0, 7));
	TestTrue(TEXT("(9,7)"), grid.IsValid(9, 7));
	return true;
}

GRID_TEST(Bounds, OneStepOutsideEachEdge)
{
	const FGrid grid = CreateGrid(10, 8);
	for (const Coord& outside : {Coord{-1, 0}, Coord{0, -1}, Coord{10, 0}, Coord{0, 8}, Coord{10, 8}})
	{
		TestFalse(TEXT("Outside is not valid"), grid.IsValid(outside));
		TestNull(TEXT("Outside has no tile"), grid.TryGetTile(outside));
		TestTrue(TEXT("Outside counts as blocked"), grid.IsBlocked(outside));
	}
	return true;
}

GRID_TEST(Bounds, TryGetIndexIsRowMajor)
{
	const FGrid grid = CreateGrid(4, 3);
	bool allMatch = true;
	for (int32 y = 0; y < 3; ++y)
	{
		for (int32 x = 0; x < 4; ++x)
		{
			allMatch = allMatch && grid.TryGetIndex(x, y) == static_cast<size_t>(y * 4 + x);
		}
	}
	TestTrue(TEXT("index == y * width + x"), allMatch);
	return true;
}

GRID_TEST(Bounds, TryGetIndexOutsideIsZero)
{
	// Documents the current contract: an invalid coordinate gives 0, the same index as (0,0). Check IsValid first.
	const FGrid grid = CreateGrid(4, 3);
	TestEqual(TEXT("(-1,5) gives 0"), grid.TryGetIndex(-1, 5), size_t{0});
	TestEqual(TEXT("(4,0) gives 0"), grid.TryGetIndex(4, 0), size_t{0});
	return true;
}

GRID_TEST(Bounds, CoordOverloadsMatch)
{
	FGrid grid = CreateGrid(5, 5);
	grid.SetTileWeight(2, 3, FGrid::kImpassableWeight);
	for (const Coord& c : {Coord{2, 3}, Coord{0, 0}, Coord{-1, 2}, Coord{5, 5}})
	{
		TestEqual(TEXT("IsValid"), grid.IsValid(c), grid.IsValid(c.x, c.y));
		TestEqual(TEXT("IsBlocked"), grid.IsBlocked(c), grid.IsBlocked(c.x, c.y));
		TestTrue(TEXT("TryGetTile"), grid.TryGetTile(c) == grid.TryGetTile(c.x, c.y));
	}
	return true;
}

// ---------------------------------------------------------------- Coordinate

GRID_TEST(Coordinate, Arithmetic)
{
	constexpr Coord sum = Coord{1, 2} + Coord{3, 4};
	static_assert(sum.x == 4 && sum.y == 6, "operator+ is constexpr");

	TestTrue(TEXT("Default is (0,0)"), Coord{} == Coord{0, 0});
	TestTrue(TEXT("+"), Coord{2, 3} + Coord{1, -4} == Coord{3, -1});
	TestTrue(TEXT("-"), Coord{2, 3} - Coord{5, 1} == Coord{-3, 2});

	Coord c{1, 1};
	c += Coord{2, 3};
	TestTrue(TEXT("+="), c == Coord{3, 4});
	c -= Coord{4, 4};
	TestTrue(TEXT("-="), c == Coord{-1, 0});

	TestTrue(TEXT("!= on x"), Coord{1, 2} != Coord{2, 2});
	TestTrue(TEXT("!= on y"), Coord{1, 2} != Coord{1, 3});
	TestFalse(TEXT("!= on equal"), Coord{1, 2} != Coord{1, 2});
	return true;
}

// ---------------------------------------------------------------- TileData

GRID_TEST(TileData, WeightBlocksWhenNegative)
{
	FGrid grid = CreateGrid(5, 5);
	grid.SetTileWeight(2, 2, 3);
	TestEqual(TEXT("Weight stored"), grid.TryGetTile(2, 2)->weight, int8_t{3});
	TestFalse(TEXT("Positive weight is walkable"), grid.IsBlocked(2, 2));

	grid.SetTileWeight(2, 2, FGrid::kImpassableWeight);
	TestTrue(TEXT("kImpassableWeight blocks"), grid.IsBlocked(2, 2));
	TestTrue(TEXT("and is a weight block"), grid.TryGetTile(2, 2)->IsWeightBlocked());

	grid.SetTileWeight(2, 2, -5);
	TestTrue(TEXT("Any negative weight blocks"), grid.IsBlocked(2, 2));

	grid.SetTileWeight(2, 2, 0);
	TestFalse(TEXT("Back to 0 is walkable"), grid.IsBlocked(2, 2));
	return true;
}

GRID_TEST(TileData, SettersIgnoreOutOfBounds)
{
	FGrid grid = CreateGrid(4, 4);
	grid.SetTileWeight(-1, 0, FGrid::kImpassableWeight);
	grid.SetTileTag(4, 4, 7);
	grid.SetTileBlocksSight(-1, -1, true);
	grid.SetTile(99, 0, FGrid::kImpassableWeight, 5);

	bool allDefault = true;
	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 4; ++x)
		{
			const FGrid::FTileData* tile = grid.TryGetTile(x, y);
			allDefault = allDefault && tile->weight == 0 && tile->tag == 0 && !tile->blocksSight;
		}
	}
	TestTrue(TEXT("No tile changed"), allDefault);
	TestFalse(TEXT("BlocksSight outside is false"), grid.BlocksSight(-1, -1));
	TestEqual(TEXT("GetTileTag outside is 0"), grid.GetTileTag(4, 4), 0);
	return true;
}

GRID_TEST(TileData, FlagsAreIndependent)
{
	FGrid grid = CreateGrid(8, 8);
	grid.SetTileBlocksSight(3, 3, true);
	TestTrue(TEXT("Sight flag set"), grid.BlocksSight(3, 3));
	TestFalse(TEXT("Sight flag does not block movement"), grid.IsBlocked(3, 3));

	grid.SetTileWeight(4, 4, FGrid::kImpassableWeight);
	TestFalse(TEXT("Impassable weight does not block sight"), grid.BlocksSight(4, 4));

	grid.SetTile(5, 5, 2, 9);
	const FGrid::FTileData* tile = grid.TryGetTile(5, 5);
	TestEqual(TEXT("SetTile weight"), tile->weight, int8_t{2});
	TestEqual(TEXT("SetTile tag"), tile->tag, 9);
	TestFalse(TEXT("SetTile leaves the sight flag"), tile->blocksSight);
	return true;
}

GRID_TEST(TileData, UnitBlocksButIsNotWeightBlock)
{
	FGrid grid = CreateGrid(5, 5);
	FGridEntity unit(1);
	TestTrue(TEXT("Placed"), grid.MoveUnitToTile({2, 2}, &unit));
	TestTrue(TEXT("Occupied tile is blocked"), grid.IsBlocked(2, 2));
	TestFalse(TEXT("but not by weight"), grid.TryGetTile(2, 2)->IsWeightBlocked());
	return true;
}

// ---------------------------------------------------------------- Distance

GRID_TEST(Distance, Manhattan)
{
	const FGrid grid = CreateGrid();
	TestEqual(TEXT("(0,0)->(3,4)"), grid.GetDistance({0, 0}, {3, 4}), 7);
	TestEqual(TEXT("Symmetric"), grid.GetDistance({3, 4}, {0, 0}), 7);
	TestEqual(TEXT("(5,5)->(2,9)"), grid.GetDistance({5, 5}, {2, 9}), 7);
	TestEqual(TEXT("Same tile"), grid.GetDistance({6, 6}, {6, 6}), 0);
	return true;
}

GRID_TEST(Distance, IgnoresTerrainAndUnits)
{
	FGrid grid = CreateGrid();
	MakeWall(grid, 4);
	FGridEntity unit(1);
	grid.MoveUnitToTile({2, 5}, &unit);
	TestEqual(TEXT("A full wall does not change the plain distance"), grid.GetDistance({0, 5}, {8, 5}), 8);
	return true;
}

GRID_TEST(Distance, LargeGridDoesNotWrap)
{
	// The widest grid with 3 rows: corner to corner is 65534 + 2 = 65536 steps, one more than uint16 holds.
	const FGrid grid = CreateGrid(65535, 3);
	TestEqual(TEXT("Corner to corner"), grid.GetDistance({0, 0}, {65534, 2}), 65536);
	return true;
}
