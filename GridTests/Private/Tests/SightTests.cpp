// HasLineOfSight / GetVisibleTiles (walls and units), HasLineOfFire (sight flag), GetFiringTiles and FindShot.
#include "Tests/GridTestsHelper.h"

#include <cstdint>

// ---------------------------------------------------------------- LineOfSight

GRID_TEST(LineOfSight, OpenGrid)
{
	const FGrid grid = CreateGrid();
	TestTrue(TEXT("Diagonal"), grid.HasLineOfSight({0, 0}, {9, 9}, true));
	TestTrue(TEXT("Shallow line"), grid.HasLineOfSight({0, 0}, {9, 3}, true));
	TestTrue(TEXT("Same tile"), grid.HasLineOfSight({4, 4}, {4, 4}, true));
	return true;
}

GRID_TEST(LineOfSight, WallBlocks)
{
	FGrid grid = CreateGrid();
	grid.SetTileWeight(5, 5, FGrid::kImpassableWeight);
	TestFalse(TEXT("Checked"), grid.HasLineOfSight({2, 5}, {8, 5}, true));
	TestFalse(TEXT("Unchecked: walls still block"), grid.HasLineOfSight({2, 5}, {8, 5}, false));
	TestTrue(TEXT("A parallel row is clear"), grid.HasLineOfSight({2, 4}, {8, 4}, true));
	return true;
}

GRID_TEST(LineOfSight, EndTilesAreIgnored)
{
	FGrid grid = CreateGrid();
	grid.SetTileWeight(2, 5, FGrid::kImpassableWeight);
	grid.SetTileWeight(8, 5, FGrid::kImpassableWeight);
	TestTrue(TEXT("Walls on both ends do not block"), grid.HasLineOfSight({2, 5}, {8, 5}, true));
	TestTrue(TEXT("Adjacent tiles always see each other"), grid.HasLineOfSight({2, 5}, {3, 5}, true));
	return true;
}

GRID_TEST(LineOfSight, UnitsBlockOnlyWhenChecked)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({5, 5}, &unit);
	TestFalse(TEXT("Checked: unit blocks"), grid.HasLineOfSight({2, 5}, {8, 5}, true));
	TestTrue(TEXT("Unchecked: unit ignored"), grid.HasLineOfSight({2, 5}, {8, 5}, false));
	return true;
}

GRID_TEST(LineOfSight, SightFlagIsNotUsed)
{
	// blocksSight belongs to HasLineOfFire only; line of sight looks at walls and units.
	FGrid grid = CreateGrid();
	grid.SetTileBlocksSight(5, 5, true);
	TestTrue(TEXT("Sight flag ignored"), grid.HasLineOfSight({2, 5}, {8, 5}, true));
	return true;
}

GRID_TEST(LineOfSight, OutOfBoundsIsFalse)
{
	const FGrid grid = CreateGrid();
	TestFalse(TEXT("Start outside"), grid.HasLineOfSight({-1, 0}, {5, 5}, true));
	TestFalse(TEXT("End outside"), grid.HasLineOfSight({5, 5}, {10, 5}, true));
	return true;
}

// ---------------------------------------------------------------- VisibleTiles

GRID_TEST(VisibleTiles, RangeZeroIsOrigin)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetVisibleTiles({4, 4}, 0, tiles, true);
	TestEqual(TEXT("One tile"), tiles.size(), size_t{1});
	TestTrue(TEXT("The origin"), Contains(tiles, {4, 4}));
	return true;
}

GRID_TEST(VisibleTiles, OpenDiamond)
{
	const FGrid grid = CreateGrid(20, 20);
	std::vector<Coord> tiles{{0, 0}};
	grid.GetVisibleTiles({10, 10}, 3, tiles, true);
	TestEqual(TEXT("1 + 2*3*4 tiles, old content cleared"), tiles.size(), size_t{25});
	TestFalse(TEXT("No duplicates"), HasDuplicates(tiles));
	return true;
}

GRID_TEST(VisibleTiles, ClippedAtCorner)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetVisibleTiles({0, 0}, 2, tiles, true);
	TestEqual(TEXT("Tiles with x+y<=2"), tiles.size(), size_t{6});
	return true;
}

GRID_TEST(VisibleTiles, WallCastsShadow)
{
	FGrid grid = CreateGrid();
	grid.SetTileWeight(4, 5, FGrid::kImpassableWeight);
	std::vector<Coord> tiles;
	grid.GetVisibleTiles({2, 5}, 7, tiles, true);
	TestTrue(TEXT("The wall itself is seen"), Contains(tiles, {4, 5}));
	TestFalse(TEXT("The tile behind it is not"), Contains(tiles, {6, 5}));
	TestTrue(TEXT("A side tile is"), Contains(tiles, {2, 6}));
	return true;
}

GRID_TEST(VisibleTiles, InvalidOriginIsEmpty)
{
	const FGrid grid = CreateGrid();
	std::vector<Coord> tiles;
	grid.GetVisibleTiles({-5, -5}, 12, tiles, true);
	TestTrue(TEXT("Nothing seen from outside the grid"), tiles.empty());
	return true;
}

// ---------------------------------------------------------------- LineOfFire

GRID_TEST(LineOfFire, SameAndAdjacentTiles)
{
	FGrid grid = CreateGrid();
	grid.SetTileBlocksSight(2, 2, true);
	grid.SetTileBlocksSight(3, 2, true);
	TestTrue(TEXT("Same tile"), grid.HasLineOfFire({2, 2}, {2, 2}));
	TestTrue(TEXT("Adjacent blockers: only end tiles"), grid.HasLineOfFire({2, 2}, {3, 2}));
	return true;
}

GRID_TEST(LineOfFire, EveryTileBetweenBlocks)
{
	for (int32 x = 1; x <= 6; ++x)
	{
		FGrid grid = CreateGrid(8, 8);
		grid.SetTileBlocksSight(x, 3, true);
		TestFalse(TEXT("A blocker anywhere on the row blocks"), grid.HasLineOfFire({0, 3}, {7, 3}));
	}
	return true;
}

GRID_TEST(LineOfFire, UnitsAndWeightsNeverBlock)
{
	FGrid grid = CreateGrid();
	FGridEntity unit(1);
	grid.MoveUnitToTile({5, 5}, &unit);
	grid.SetTileWeight(6, 5, FGrid::kImpassableWeight);
	TestTrue(TEXT("Unit and impassable tile let shots through"), grid.HasLineOfFire({2, 5}, {8, 5}));
	return true;
}

GRID_TEST(LineOfFire, OutOfBoundsIsFalse)
{
	const FGrid grid = CreateGrid();
	TestFalse(TEXT("From outside"), grid.HasLineOfFire({-1, 0}, {5, 5}));
	TestFalse(TEXT("To outside"), grid.HasLineOfFire({5, 5}, {5, 10}));
	return true;
}

GRID_TEST(LineOfFire, RandomMapsAreSymmetric)
{
	// Fixed-seed LCG: 20 maps of 8x8 with ~20% sight blockers, every ordered pair checked both ways.
	uint32_t seed = 12345u;
	auto next = [&seed]()
	{
		seed = seed * 1664525u + 1013904223u;
		return seed >> 16;
	};

	int asymmetric = 0;
	int blockedPairs = 0;
	for (int map = 0; map < 20; ++map)
	{
		FGrid grid = CreateGrid(8, 8);
		for (int32 y = 0; y < 8; ++y)
		{
			for (int32 x = 0; x < 8; ++x)
			{
				grid.SetTileBlocksSight(x, y, next() % 5 == 0);
			}
		}
		for (int32 a = 0; a < 64; ++a)
		{
			for (int32 b = a + 1; b < 64; ++b)
			{
				const Coord from{a % 8, a / 8};
				const Coord to{b % 8, b / 8};
				const bool forward = grid.HasLineOfFire(from, to);
				asymmetric += forward != grid.HasLineOfFire(to, from) ? 1 : 0;
				blockedPairs += forward ? 0 : 1;
			}
		}
	}
	TestEqual(TEXT("Asymmetric pairs"), asymmetric, 0);
	TestGreaterThan(TEXT("The maps really block some shots"), blockedPairs, 0);
	return true;
}

// ---------------------------------------------------------------- FiringTiles

GRID_TEST(FiringTiles, LineOfFireOffGivesOnlyFrom)
{
	FGrid grid = CreateGrid();
	grid.SetTileBlocksSight(6, 5, true);
	std::vector<Coord> tiles{{0, 0}, {1, 1}};
	grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("One tile, old content cleared"), tiles.size(), size_t{1});
	TestTrue(TEXT("It is from"), !tiles.empty() && tiles[0] == Coord{5, 5});
	return true;
}

GRID_TEST(FiringTiles, NoCoverGivesOnlyFrom)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	std::vector<Coord> tiles;
	grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("Nothing to lean around"), tiles.size(), size_t{1});
	return true;
}

GRID_TEST(FiringTiles, CoverGivesBothSideSteps)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	grid.SetTileBlocksSight(6, 5, true);
	std::vector<Coord> tiles;
	grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("from + 2 lean tiles"), tiles.size(), size_t{3});
	TestTrue(TEXT("from first"), !tiles.empty() && tiles[0] == Coord{5, 5});
	TestTrue(TEXT("(5,6)"), Contains(tiles, {5, 6}));
	TestTrue(TEXT("(5,4)"), Contains(tiles, {5, 4}));
	return true;
}

GRID_TEST(FiringTiles, BlockedSideSteps)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	grid.SetTileBlocksSight(6, 5, true);
	grid.SetTileWeight(5, 4, FGrid::kImpassableWeight);
	std::vector<Coord> tiles;
	grid.GetFiringTiles({5, 5}, tiles);
	TestFalse(TEXT("No lean onto an impassable tile"), Contains(tiles, {5, 4}));
	TestTrue(TEXT("Other side still open"), Contains(tiles, {5, 6}));

	grid.SetTileBlocksSight(6, 6, true);
	grid.GetFiringTiles({5, 5}, tiles);
	TestFalse(TEXT("No lean when the diagonal tile blocks sight"), Contains(tiles, {5, 6}));
	TestEqual(TEXT("Only from left"), tiles.size(), size_t{1});
	return true;
}

GRID_TEST(FiringTiles, MapEdgeAndUnits)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	grid.SetTileBlocksSight(6, 0, true);
	FGridEntity unit(1);
	grid.MoveUnitToTile({5, 1}, &unit);
	std::vector<Coord> tiles;
	grid.GetFiringTiles({5, 0}, tiles);
	TestEqual(TEXT("from + the one side inside the map"), tiles.size(), size_t{2});
	TestTrue(TEXT("Leaning onto a unit's tile is allowed"), Contains(tiles, {5, 1}));
	return true;
}

GRID_TEST(FiringTiles, NoDuplicatesBetweenCovers)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	grid.SetTileBlocksSight(6, 5, true);
	grid.SetTileBlocksSight(4, 5, true);
	std::vector<Coord> tiles;
	grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("Both covers share the same two side steps"), tiles.size(), size_t{3});
	TestFalse(TEXT("No duplicates"), HasDuplicates(tiles));
	return true;
}

// ---------------------------------------------------------------- FindShot

GRID_TEST(FindShot, RangeBand)
{
	const FGrid grid = CreateGrid();
	Coord fireTile{-1, -1};
	TestTrue(TEXT("Distance 3 in band 1..3"), grid.FindShot({2, 2}, {5, 2}, 1, 3, fireTile));
	TestTrue(TEXT("Fires from its own tile"), fireTile == Coord{2, 2});
	TestFalse(TEXT("Distance 3 above max 2"), grid.FindShot({2, 2}, {5, 2}, 1, 2, fireTile));
	TestFalse(TEXT("Distance 1 under min 2"), grid.FindShot({2, 2}, {3, 2}, 2, 4, fireTile));
	return true;
}

GRID_TEST(FindShot, LeansOutAroundCover)
{
	FGrid grid = CreateGrid();
	grid.SetTileBlocksSight(6, 5, true);
	Coord fireTile{-1, -1};
	TestTrue(TEXT("Line of fire off: cover ignored"), grid.FindShot({5, 5}, {8, 5}, 1, 4, fireTile));
	TestTrue(TEXT("from its own tile"), fireTile == Coord{5, 5});

	grid.SetLineOfFireEnabled(true);
	TestFalse(TEXT("No straight shot"), grid.HasLineOfFire({5, 5}, {8, 5}));
	TestTrue(TEXT("Found by leaning out"), grid.FindShot({5, 5}, {8, 5}, 1, 4, fireTile));
	TestTrue(TEXT("From the first lean tile (5,6)"), fireTile == Coord{5, 6});
	TestTrue(TEXT("which has line of fire"), grid.HasLineOfFire(fireTile, {8, 5}));
	TestFalse(TEXT("Out of reach after leaning (max 3)"), grid.FindShot({5, 5}, {8, 5}, 1, 3, fireTile));
	return true;
}

GRID_TEST(FindShot, MaxRangeOneDoesNotLean)
{
	FGrid grid = CreateGrid();
	grid.SetLineOfFireEnabled(true);
	grid.SetTileBlocksSight(6, 5, true);
	Coord fireTile{-1, -1};
	// (6,4) is 1 step from the lean tile (5,4) but 2 from (5,5): a melee weapon never leans.
	TestFalse(TEXT("Melee does not lean out"), grid.FindShot({5, 5}, {6, 4}, 1, 1, fireTile));
	TestTrue(TEXT("Range 2 reaches it from its own tile"), grid.FindShot({5, 5}, {6, 4}, 1, 2, fireTile));
	return true;
}
