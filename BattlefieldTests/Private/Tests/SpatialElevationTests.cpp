// Phase 3 of docs/features/37: heights, movement over them and sight.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	void RaiseCell(FBattlefield& field, int32 x, int32 y, int16 steps)
	{
		FHeightMap heights = *field.GetHeights();
		heights.SetCellSteps(x, y, steps);
		field.SetHeights(0, heights);
	}

	// 9x9 map with scattered sight blockers (and, when asked, hills), the same every run.
	FBattlefield Scattered(bool hills)
	{
		FBattlefield field = Field(9, 9);
		field.DefineTerrain(Terrain(1, 0, true));
		uint32 seed = 12345;
		const auto roll = [&seed](uint32 range)
		{
			seed = seed * 1103515245u + 12345u;
			return (seed >> 16) % range;
		};
		for (int i = 0; i < 18; ++i)
		{
			const int32 x = static_cast<int32>(roll(9));
			const int32 y = static_cast<int32>(roll(9));
			field.SetTerrain({0, x, y}, 1);
		}
		if (hills)
		{
			for (int i = 0; i < 6; ++i)
			{
				const int32 x = static_cast<int32>(roll(9));
				const int32 y = static_cast<int32>(roll(9));
				RaiseCell(field, x, y, static_cast<int16>(1 + roll(4)));
			}
		}
		return field;
	}
}

SPATIAL_TEST(Elevation, B45_ElevationDifferences)
{
	FBattlefield field = Field();
	RaiseCell(field, 5, 5, 3);
	field.RegisterUnit(Unit(1, 5, 5));
	field.RegisterUnit(Unit(2, 0, 0));
	TestEqual(TEXT("Cells"), field.GetElevationDelta({0, 5, 5}, {0, 0, 0}), 3.0f);
	TestEqual(TEXT("Units"), field.GetUnitElevationDelta(2, 1), -3.0f);
	TestEqual(TEXT("Unknown unit"), field.GetUnitElevationDelta(1, 9), 0.0f);
	return true;
}

SPATIAL_TEST(Elevation, G05_NeighboursMayDiffer)
{
	FBattlefield field = Field(5, 1);
	RaiseCell(field, 2, 0, 4);
	TestEqual(TEXT("Ramp"), field.GetElevation({0, 1, 0}), 2.0f);
	TestEqual(TEXT("Top"), field.GetElevation({0, 2, 0}), 4.0f);
	TestTrue(TEXT("Still consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Elevation, G18_AdjacencyFollowsRules)
{
	FBattlefield field = Field(5, 1);
	RaiseCell(field, 2, 0, 4);
	field.RegisterUnit(Unit(1, 0, 0));
	FMoveRules rules;
	TestTrue(TEXT("No limit"), field.CanStep(1, {0, 1, 0}, rules));
	rules.maxStepUp = 1.0f;
	TestFalse(TEXT("Too high"), field.CanStep(1, {0, 1, 0}, rules));
	TestFalse(TEXT("Not adjacent"), field.CanStep(1, {0, 2, 0}, FMoveRules{}));
	return true;
}

SPATIAL_TEST(Elevation, G18_DiagonalsDoNotCutCorners)
{
	FBattlefield field = Field();
	field.DefineTerrain(Terrain(1, -1));
	field.SetTerrain({0, 1, 0}, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	FMoveRules rules;
	rules.adjacency = EAdjacency::Eight;
	TestFalse(TEXT("Past a wall corner"), field.CanStep(1, {0, 1, 1}, rules));
	field.SetTerrain({0, 1, 0}, 0);
	TestTrue(TEXT("Open"), field.CanStep(1, {0, 1, 1}, rules));
	return true;
}

SPATIAL_TEST(Elevation, G19_PathCostsTheClimb)
{
	FBattlefield field = Field(5, 1);
	RaiseCell(field, 2, 0, 4);
	field.RegisterUnit(Unit(1, 0, 0));
	FPathResult path;
	FMoveRules rules;
	TestTrue(TEXT("Over the hill"), field.FindPath(1, {0, 4, 0}, rules, path));
	TestEqual(TEXT("Flat price"), path.cost, 4.0f);
	TestEqual(TEXT("Both ends"), path.spots.size(), size_t{5});
	rules.climbCost = 1.0f;
	field.FindPath(1, {0, 4, 0}, rules, path);
	TestEqual(TEXT("Two rises of 2"), path.cost, 8.0f);
	TestFalse(TEXT("Over budget"), field.FindPath(1, {0, 4, 0}, rules, path, 7.0f));
	TestTrue(TEXT("Cleared"), path.spots.empty());
	return true;
}

SPATIAL_TEST(Elevation, G19_PathGoesAroundAPeak)
{
	FBattlefield field = Field(5, 5);
	RaiseCell(field, 2, 2, 10);
	field.RegisterUnit(Unit(1, 0, 2));
	FMoveRules rules;
	rules.climbCost = 1.0f;
	FPathResult path;
	TestTrue(TEXT("Found"), field.FindPath(1, {0, 4, 2}, rules, path));
	TestEqual(TEXT("The flat detour"), path.cost, 8.0f);
	TestTrue(TEXT("Not over the top"), std::ranges::find(path.spots, FSpot{0, 2, 2}) == path.spots.end());
	return true;
}

SPATIAL_TEST(Elevation, G20_SlopeLimit)
{
	FBattlefield field = Field(5, 1);
	RaiseCell(field, 2, 0, 4);
	field.RegisterUnit(Unit(1, 0, 0));
	FMoveRules rules;
	rules.maxSlope = 45.0f;
	TestFalse(TEXT("76 degrees is too steep"), field.CanStep(1, {0, 1, 0}, rules));
	rules.tileSize = 10.0f;
	TestTrue(TEXT("Gentle on big tiles"), field.CanStep(1, {0, 1, 0}, rules));
	return true;
}

SPATIAL_TEST(Elevation, G21_DropsLimitDescent)
{
	FBattlefield field = Field(5, 1);
	RaiseCell(field, 2, 0, 4);
	field.RegisterUnit(Unit(1, 2, 0));
	FMoveRules rules;
	rules.maxDrop = 1.0f;
	TestFalse(TEXT("Drop of 2"), field.CanStep(1, {0, 3, 0}, rules));
	rules.maxDrop = 2.0f;
	TestTrue(TEXT("Allowed"), field.CanStep(1, {0, 3, 0}, rules));
	const auto steep = field.GetHeights()->FindSteepCells(45.0f);
	TestEqual(TEXT("Discontinuities are listed"), steep.size(), size_t{2});
	TestTrue(TEXT("Both sides of the raised cell"), steep.size() == 2 && steep[0].x == 1 && steep[1].x == 3);
	return true;
}

SPATIAL_TEST(Elevation, G19_ReachableAndBlockedByUnits)
{
	FBattlefield field = Field(5, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	std::vector<FSpot> reach;
	field.GetReachable(1, 2.0f, FMoveRules{}, reach);
	TestEqual(TEXT("Start plus two"), reach.size(), size_t{3});
	field.RegisterUnit(Unit(2, 2, 0));
	FPathResult path;
	TestFalse(TEXT("Unit in the corridor"), field.FindPath(1, {0, 4, 0}, FMoveRules{}, path));
	field.GetReachable(9, 2.0f, FMoveRules{}, reach);
	TestTrue(TEXT("Unknown unit"), reach.empty());
	return true;
}

SPATIAL_TEST(Elevation, G24_HillsBlockSight)
{
	FBattlefield field = Field(5, 1);
	TestTrue(TEXT("Flat"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	RaiseCell(field, 2, 0, 4);
	TestFalse(TEXT("Hill in the way"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	TestTrue(TEXT("Tall observers"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}, 10.0f, 10.0f));
	return true;
}

SPATIAL_TEST(Elevation, G24_HighGroundSeesOverLowWalls)
{
	FBattlefield field = Field(7, 1);
	FTerrainType wall = Terrain(1, -1, true);
	wall.sightHeight = 2.0f;
	field.DefineTerrain(wall);
	field.SetTerrain({0, 5, 0}, 1);
	TestFalse(TEXT("From the ground"), field.HasLineOfSight({0, 0, 0}, {0, 6, 0}));
	RaiseCell(field, 0, 0, 10);
	TestTrue(TEXT("From the hill"), field.HasLineOfSight({0, 0, 0}, {0, 6, 0}));
	wall.sightHeight = 0.0f;
	field.DefineTerrain(wall);
	TestFalse(TEXT("Endless blocker"), field.HasLineOfSight({0, 0, 0}, {0, 6, 0}));
	return true;
}

SPATIAL_TEST(Elevation, B42_BlockersAreListed)
{
	FBattlefield field = Field(5, 1);
	field.DefineTerrain(Terrain(1, 0, true));
	field.SetTerrain({0, 1, 0}, 1);
	field.SetTerrain({0, 3, 0}, 1);
	TestTrue(TEXT("Both, nearest first"),
	         field.GetSightBlockers({0, 0, 0}, {0, 4, 0}) == std::vector<FSpot>{{0, 1, 0}, {0, 3, 0}});
	return true;
}

SPATIAL_TEST(Elevation, B46_SightFollowsChanges)
{
	FBattlefield field = Field(5, 1);
	field.DefineTerrain(Terrain(1, 0, true));
	field.SetTerrain({0, 2, 0}, 1);
	TestFalse(TEXT("Blocked"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	field.SetTerrain({0, 2, 0}, 0);
	TestTrue(TEXT("Cleared"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	RaiseCell(field, 2, 0, 5);
	TestFalse(TEXT("Raised"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	return true;
}

SPATIAL_TEST(Elevation, B47_FlatSightMatchesTheGrid)
{
	const FBattlefield field = Scattered(false);
	bool same = true;
	for (int32 a = 0; a < 81; ++a)
	{
		for (int32 b = 0; b < 81; ++b)
		{
			const bool grid = field.GetGrid()->HasLineOfFire({a % 9, a / 9}, {b % 9, b / 9});
			same = same && grid == field.HasLineOfSight({0, a % 9, a / 9}, {0, b % 9, b / 9});
		}
	}
	TestTrue(TEXT("Same answer as FGrid::HasLineOfFire"), same);
	return true;
}

SPATIAL_TEST(Elevation, G24_SightIsSymmetric)
{
	const FBattlefield field = Scattered(true);
	bool symmetric = true;
	for (int32 a = 0; a < 81; ++a)
	{
		for (int32 b = 0; b < 81; ++b)
		{
			const FSpot first{0, a % 9, a / 9};
			const FSpot second{0, b % 9, b / 9};
			symmetric = symmetric && field.HasLineOfSight(first, second, 2.0f, 0.5f) ==
				field.HasLineOfSight(second, first, 0.5f, 2.0f);
		}
	}
	TestTrue(TEXT("Swapping ends and heights"), symmetric);
	return true;
}

SPATIAL_TEST(Elevation, G02_ConfigLoadsHeights)
{
	FBattlefieldConfig config;
	config.width = 1;
	config.height = 1;
	config.heightStep = 0.25f;
	config.corners = {2, 2, 2, 2};
	FBattlefield field;
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	TestEqual(TEXT("Half a unit"), field.GetElevation({0, 0, 0}), 0.5f);
	config.corners = {1};
	TestFalse(TEXT("Wrong count"), FBattlefield::Load(config, field));
	config.corners.clear();
	config.heightStep = 0.0f;
	TestFalse(TEXT("No step"), FBattlefield::Load(config, field));
	return true;
}

SPATIAL_TEST(Elevation, G24_NonFiniteInputsAreRefused)
{
	FBattlefield field = Field(5, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	const float nan = std::nanf("");
	TestFalse(TEXT("No sight with a NaN eye"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}, nan, 1.0f));
	std::vector<FSpot> reach;
	field.GetReachable(1, nan, FMoveRules{}, reach);
	TestTrue(TEXT("No reach on a NaN budget"), reach.empty());
	FPathResult path;
	TestFalse(TEXT("No path on a NaN limit"), field.FindPath(1, {0, 4, 0}, FMoveRules{}, path, nan));
	return true;
}

SPATIAL_TEST(Elevation, B55_HeightNotice)
{
	FBattlefield field = Field();
	int32 notices = 0;
	field.Subscribe([&](const FBattlefieldChange& change)
	{
		notices += change.type == EBattlefieldChange::Height ? 1 : 0;
	});
	RaiseCell(field, 1, 1, 1);
	TestFalse(TEXT("Wrong size refused"), field.SetHeights(0, FHeightMap(2, 2)));
	TestEqual(TEXT("One notice"), notices, 1);
	return true;
}
