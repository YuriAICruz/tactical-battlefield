// Phase 4 of docs/features/37: environment objects, footprints, rotation and vertical occupancy.
#include "Tests/SpatialTestsHelper.h"
#include <limits>

namespace
{
	FEnvironmentObject Object(int32 id, int32 x, int32 y, bool blocksMove = true)
	{
		FEnvironmentObject object;
		object.id = id;
		object.kind = "rock";
		object.origin = {0, x, y};
		object.blocksMove = blocksMove;
		return object;
	}

	FUnitRecord Bar(uint32 id, int32 x, int32 y)
	{
		FUnitRecord unit = Unit(id, x, y);
		unit.footprint = {{0, 0}, {1, 0}, {2, 0}};
		return unit;
	}
}

SPATIAL_TEST(Objects, B13_RegisterFeatures)
{
	FBattlefield field = Field();
	FEnvironmentObject building = Object(1, 2, 2);
	building.kind = "building";
	building.footprint = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
	TestTrue(TEXT("Added"), field.AddObject(building));
	TestTrue(TEXT("Every cell knows it"), field.GetObjectsAt({0, 3, 3}) == std::vector<int32>{1});
	TestFalse(TEXT("Used id"), field.AddObject(Object(1, 8, 8)));
	TestFalse(TEXT("Partly outside"), field.AddObject(Object(2, 10, 0)));
	TestFalse(TEXT("Blocking on blocking"), field.AddObject(Object(2, 3, 3)));
	TestTrue(TEXT("Vegetation may share"), field.AddObject(Object(2, 3, 3, false)));
	FRegionReport report;
	field.GetRegion(0, {0, 0}, {9, 9}, report);
	TestEqual(TEXT("Region lists objects"), report.objects.size(), size_t{2});
	return true;
}

SPATIAL_TEST(Objects, B14_RemoveFeature)
{
	FBattlefield field = Field();
	field.AddObject(Object(1, 4, 4));
	TestFalse(TEXT("Cell taken"), field.RegisterUnit(Unit(1, 4, 4)));
	TestTrue(TEXT("Removed"), field.RemoveObject(1));
	TestNull(TEXT("No record"), field.GetObject(1));
	TestTrue(TEXT("No reference"), field.GetObjectsAt({0, 4, 4}).empty());
	TestTrue(TEXT("Cell free"), field.RegisterUnit(Unit(1, 4, 4)));
	TestFalse(TEXT("Twice"), field.RemoveObject(1));
	return true;
}

SPATIAL_TEST(Objects, B15_StaysInStepWithTheGrid)
{
	FBattlefield field = Field();
	field.DefineTerrain(Terrain(1, 2));
	field.AddObject(Object(1, 1, 1));
	field.SetTerrain({0, 1, 1}, 1);
	TestTrue(TEXT("Object survives a terrain change"), field.GetObjectsAt({0, 1, 1}).size() == 1);
	TestTrue(TEXT("Move"), field.MoveObject(1, {0, 5, 5}, 0));
	TestTrue(TEXT("Old cell clear"), field.GetObjectsAt({0, 1, 1}).empty());
	TestFalse(TEXT("Move outside"), field.MoveObject(1, {0, 99, 0}, 0));
	TestTrue(TEXT("Stayed"), field.GetObjectsAt({0, 5, 5}).size() == 1);
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Objects, B19_LargeUnits)
{
	FBattlefield field = Field();
	TestTrue(TEXT("Added"), field.RegisterUnit(Bar(1, 0, 0)));
	TestFalse(TEXT("Overlap"), field.RegisterUnit(Unit(2, 2, 0)));
	TestFalse(TEXT("Over the edge"), field.RegisterUnit(Bar(2, 8, 0)));
	TestEqual(TEXT("All cells"), field.GetUnitCells(1).size(), size_t{3});
	return true;
}

SPATIAL_TEST(Objects, B20_FootprintShapes)
{
	FBattlefield field = Field();
	FUnitRecord angle = Unit(1, 3, 3);
	angle.footprint = {{0, 0}, {1, 0}, {0, 1}};
	field.RegisterUnit(angle);
	TestEqual(TEXT("Arm"), field.GetUnitAt({0, 4, 3}), 1u);
	TestEqual(TEXT("Hole stays free"), field.GetUnitAt({0, 4, 4}), 0u);
	TestTrue(TEXT("Something else fits there"), field.RegisterUnit(Unit(2, 4, 4)));
	return true;
}

SPATIAL_TEST(Objects, B21_Rotation)
{
	TestTrue(TEXT("Quarter turn"), FBattlefield::Rotate({1, 0}, 1) == FGrid::FGridCoordinate{0, 1});
	TestTrue(TEXT("Three quarters"), FBattlefield::Rotate({1, 0}, 3) == FGrid::FGridCoordinate{0, -1});
	FBattlefield field = Field();
	field.RegisterUnit(Bar(1, 4, 4));
	TestTrue(TEXT("Turned"), field.RotateUnit(1, 1));
	TestEqual(TEXT("Now vertical"), field.GetUnitAt({0, 4, 6}), 1u);
	TestEqual(TEXT("Old arm free"), field.GetUnitAt({0, 6, 4}), 0u);
	field.RegisterUnit(Unit(2, 2, 4));
	TestFalse(TEXT("Blocked turn"), field.RotateUnit(1, 2));
	TestEqual(TEXT("Kept"), field.GetUnit(1)->rotation, 1);
	TestFalse(TEXT("Bad value"), field.RotateUnit(1, 4));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Objects, B50_UnitNavigationRules)
{
	FBattlefield field = Field(5, 3);
	field.RegisterUnit(Unit(1, 0, 1));
	FEnvironmentObject mud = Object(1, 2, 1, false);
	mud.extraCost = 5;
	field.AddObject(mud);
	FMoveRules rules;
	rules.adjacency = EAdjacency::Eight;
	TestTrue(TEXT("Stored"), field.SetMoveRules(1, rules));
	FPathResult path;
	TestTrue(TEXT("Found"), field.FindPath(1, {0, 4, 1}, path));
	TestEqual(TEXT("Diagonals go around the mud for free"), path.cost, 4.0f);
	field.RemoveUnit(1);
	TestTrue(TEXT("Rules leave with the unit"), field.GetMoveRules(1).adjacency == EAdjacency::Four);
	TestFalse(TEXT("Unknown unit"), field.SetMoveRules(1, rules));
	return true;
}

SPATIAL_TEST(Objects, B50_LargeUnitsNeedRoom)
{
	FBattlefield field = Field(6, 4);
	FUnitRecord tank = Unit(1, 0, 0);
	tank.footprint = {{0, 0}, {0, 1}};
	field.RegisterUnit(tank);
	field.AddObject(Object(1, 3, 1));
	FPathResult path;
	TestTrue(TEXT("Below the rock"), field.FindPath(1, {0, 5, 0}, FMoveRules{}, path));
	field.AddObject(Object(2, 3, 3));
	TestTrue(TEXT("Row 0 cannot hold both halves"), !field.FindPath(1, {0, 5, 0}, FMoveRules{}, path));
	return true;
}

// Same intent as B50_LargeUnitsNeedRoom with a map where the unit can fit (see docs/features/37-questions.md Q22).
SPATIAL_TEST(Objects, B50_LargeUnitsGoAroundWhereTheyFit)
{
	FBattlefield field = Field(6, 4);
	FUnitRecord tank = Unit(1, 0, 0);
	tank.footprint = {{0, 0}, {0, 1}};
	field.RegisterUnit(tank);
	field.AddObject(Object(1, 3, 1));
	FPathResult path;
	TestTrue(TEXT("Through rows 2 and 3"), field.FindPath(1, {0, 5, 0}, FMoveRules{}, path));
	TestTrue(TEXT("Passes below the rock"),
	         std::ranges::find(path.spots, FSpot{0, 3, 2}) != path.spots.end());
	field.AddObject(Object(2, 3, 3));
	TestFalse(TEXT("No gap two rows high is left"), field.FindPath(1, {0, 5, 0}, FMoveRules{}, path));
	return true;
}

SPATIAL_TEST(Objects, B21_RotationMeetsObjectsAndDeployment)
{
	FBattlefield field = Field();
	field.RegisterUnit(Bar(1, 4, 4));
	field.AddObject(Object(1, 4, 6));
	TestFalse(TEXT("Rock in the turned footprint"), field.RotateUnit(1, 1));
	FEnvironmentObject fence = Object(2, 0, 0);
	fence.footprint = {{0, 0}, {1, 0}};
	field.AddObject(fence);
	TestTrue(TEXT("Object turns when moved"), field.MoveObject(2, {0, 8, 0}, 1));
	TestTrue(TEXT("Now runs down"), field.GetObjectsAt({0, 8, 1}) == std::vector<int32>{2});
	FUnitRecord bad = Unit(2, 0, 9);
	bad.rotation = 5;
	TestTrue(TEXT("Bad rotation"), field.CheckDeployment(bad) == EDeployResult::InvalidUnit);
	bad = Unit(2, 0, 9);
	bad.height = std::numeric_limits<float>::infinity();
	TestTrue(TEXT("Endless height"), field.CheckDeployment(bad) == EDeployResult::InvalidUnit);
	TestFalse(TEXT("Also refused directly"), field.RegisterUnit(bad));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Objects, B14_ResetRestoresObjectsAndRules)
{
	FBattlefield field = Field();
	field.AddObject(Object(1, 1, 1));
	field.RegisterUnit(Unit(1, 3, 3));
	FMoveRules rules;
	rules.adjacency = EAdjacency::Eight;
	field.SetMoveRules(1, rules);
	field.MarkInitialState();
	field.RemoveObject(1);
	field.RemoveUnit(1);
	field.Reset();
	TestTrue(TEXT("Object back"), field.GetObjectsAt({0, 1, 1}) == std::vector<int32>{1});
	TestTrue(TEXT("Rules back"), field.GetMoveRules(1).adjacency == EAdjacency::Eight);
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Objects, G16_VerticalOccupancy)
{
	FBattlefield field = Field();
	FEnvironmentObject beam = Object(1, 2, 2);
	beam.zOffset = 2.0f;
	field.AddObject(beam);
	TestTrue(TEXT("Unit fits under it"), field.RegisterUnit(Unit(1, 2, 2)));
	const std::vector<FOccupant> occupants = field.GetOccupants({0, 2, 2});
	TestEqual(TEXT("Both listed"), occupants.size(), size_t{2});
	TestTrue(TEXT("Unit is lower"), occupants.front().isUnit);
	TestEqual(TEXT("Beam bottom"), occupants.back().bottom, 2.0f);
	return true;
}

SPATIAL_TEST(Objects, G17_CollisionUsesHeights)
{
	FBattlefield field = Field();
	FEnvironmentObject beam = Object(1, 2, 2);
	beam.zOffset = 2.0f;
	field.AddObject(beam);
	FUnitRecord giant = Unit(1, 2, 2);
	giant.height = 3.0f;
	TestFalse(TEXT("Too tall"), field.RegisterUnit(giant));
	TestTrue(TEXT("Above the beam is free"), !field.Collides({0, 2, 2}, 3.0f, 4.0f));
	TestTrue(TEXT("Inside it is not"), field.Collides({0, 2, 2}, 2.5f, 2.6f));
	TestTrue(TEXT("Touching is not overlapping"), !field.Collides({0, 2, 2}, 0.0f, 2.0f));
	return true;
}

SPATIAL_TEST(Objects, G29_HeightChangesKeepQueriesRight)
{
	FBattlefield field = Field(5, 1);
	FEnvironmentObject wall = Object(1, 2, 0);
	wall.blocksSight = true;
	wall.height = 2.0f;
	field.AddObject(wall);
	TestFalse(TEXT("Wall hides"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	FHeightMap heights = *field.GetHeights();
	heights.SetCellSteps(0, 0, 8);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Seen from the new hill"), field.HasLineOfSight({0, 0, 0}, {0, 4, 0}));
	TestEqual(TEXT("Occupancy stays with the ground"), field.GetOccupants({0, 2, 0}).front().bottom, 0.0f);
	TestTrue(TEXT("Still consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Objects, B13_BadRecordsAndConfig)
{
	FBattlefield field = Field();
	FEnvironmentObject bad = Object(0, 1, 1);
	TestFalse(TEXT("Id zero"), field.AddObject(bad));
	bad = Object(1, 1, 1);
	bad.height = 0.0f;
	TestFalse(TEXT("Flat object"), field.AddObject(bad));
	bad = Object(1, 1, 1);
	bad.extraCost = -1;
	TestFalse(TEXT("Negative cost"), field.AddObject(bad));
	FBattlefieldConfig config;
	config.width = 2;
	config.height = 2;
	config.objects = {Object(1, 0, 0)};
	config.units = {Unit(1, 0, 0)};
	TestFalse(TEXT("Unit inside a rock"), FBattlefield::Load(config, field));
	config.units.clear();
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	return true;
}
