// Phase 1 of docs/features/37: battlefield core and queries.
#include "Tests/SpatialTestsHelper.h"

using Coord = FGrid::FGridCoordinate;

SPATIAL_TEST(Core, B01_InitFromExistingGrid)
{
	FGrid grid(4, 3);
	grid.SetTile(2, 1, 3, 7);
	grid.SetTileBlocksSight(2, 1, true);
	const FBattlefield field(grid);
	TestEqual(TEXT("Width"), field.GetWidth(), 4);
	TestEqual(TEXT("Height"), field.GetHeight(), 3);
	TestEqual(TEXT("Terrain from tag"), field.GetTerrain({0, 2, 1}), 7);
	TestEqual(TEXT("Weight"), field.GetGrid()->TryGetTile(2, 1)->weight, 3);
	TestTrue(TEXT("Sight flag"), field.GetGrid()->BlocksSight(2, 1));
	TestEqual(TEXT("No units"), field.GetUnitIds().size(), size_t{0});
	return true;
}

SPATIAL_TEST(Core, B02_ValidateDimensionsAndBounds)
{
	const FBattlefield field = Field(5, 4);
	std::vector<std::string> problems;
	TestTrue(TEXT("Consistent"), field.Validate(problems));
	TestTrue(TEXT("Corner inside"), field.IsValid({0, 4, 3}));
	TestFalse(TEXT("Past width"), field.IsValid({0, 5, 3}));
	TestFalse(TEXT("Negative"), field.IsValid({0, -1, 0}));
	TestFalse(TEXT("Unknown layer"), field.IsValid({1, 0, 0}));
	TestNull(TEXT("No grid for a bad layer"), field.GetGrid(1));
	return true;
}

SPATIAL_TEST(Core, B03_LoadConfig)
{
	FBattlefieldConfig config;
	config.width = 3;
	config.height = 2;
	config.terrainTypes = {Terrain(1, 2), Terrain(2, -1, true)};
	config.terrain = {0, 1, 2, 0, 0, 1};
	config.units = {Unit(5, 0, 1)};
	FBattlefield field;
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	TestEqual(TEXT("Terrain"), field.GetTerrain({0, 2, 0}), 2);
	TestTrue(TEXT("Impassable applied"), field.GetGrid()->TryGetTile(2, 0)->IsWeightBlocked());
	TestEqual(TEXT("Unit"), field.GetUnitAt({0, 0, 1}), 5u);
	return true;
}

SPATIAL_TEST(Core, B03_BadConfigChangesNothing)
{
	FBattlefield field = Field(2, 2);
	std::string error;
	FBattlefieldConfig config;
	config.width = 3;
	config.height = 3;
	config.terrain = {1, 2};
	TestFalse(TEXT("Wrong terrain size"), FBattlefield::Load(config, field, &error));
	TestFalse(TEXT("Has a message"), error.empty());
	config.terrain.assign(9, 4);
	TestFalse(TEXT("Unknown terrain"), FBattlefield::Load(config, field));
	config.terrain.clear();
	config.units = {Unit(1, 9, 9)};
	TestFalse(TEXT("Unit outside"), FBattlefield::Load(config, field));
	TestEqual(TEXT("Untouched"), field.GetWidth(), 2);
	return true;
}

SPATIAL_TEST(Core, B05_ResetLeavesNothingBehind)
{
	FBattlefield field = Field();
	field.DefineTerrain(Terrain(1, 2));
	field.MarkInitialState();
	field.SetTerrain({0, 1, 1}, 1);
	field.RegisterUnit(Unit(1, 3, 3));
	field.Reset();
	TestEqual(TEXT("Terrain back"), field.GetTerrain({0, 1, 1}), 0);
	TestEqual(TEXT("No unit"), field.GetUnitAt({0, 3, 3}), 0u);
	TestNull(TEXT("No record"), field.GetUnit(1));
	TestTrue(TEXT("Consistent"), Consistent(field));
	TestTrue(TEXT("Id usable again"), field.RegisterUnit(Unit(1, 3, 3)));
	return true;
}

SPATIAL_TEST(Core, B06_CloneIsIndependent)
{
	FBattlefield original = Field();
	original.DefineTerrain(Terrain(1, 2));
	original.RegisterUnit(Unit(1, 1, 1));
	int32 notices = 0;
	original.Subscribe([&](const FBattlefieldChange&) { ++notices; });
	FBattlefield clone = original;
	clone.MoveUnit(1, {0, 5, 5});
	clone.SetTerrain({0, 2, 2}, 1);
	TestEqual(TEXT("Original unit stays"), original.GetUnitAt({0, 1, 1}), 1u);
	TestEqual(TEXT("Original terrain stays"), original.GetTerrain({0, 2, 2}), 0);
	TestEqual(TEXT("Listeners not copied"), notices, 0);
	TestTrue(TEXT("Both consistent"), Consistent(original) && Consistent(clone));
	return true;
}

SPATIAL_TEST(Core, B10_TerrainPropertiesAreStored)
{
	FBattlefield field = Field();
	FTerrainType forest = Terrain(3, 1);
	forest.name = "forest";
	forest.concealment = 40;
	forest.environment = 5u;
	field.DefineTerrain(forest);
	field.SetTerrain({0, 4, 4}, 3);
	const FTerrainType* stored = field.FindTerrain(field.GetTerrain({0, 4, 4}));
	TestNotNull(TEXT("Found"), stored);
	TestEqual(TEXT("Concealment"), stored->concealment, 40);
	TestEqual(TEXT("Environment"), stored->environment, 5u);
	forest.moveWeight = 2;
	field.DefineTerrain(forest);
	TestEqual(TEXT("Cells follow a redefinition"), field.GetGrid()->TryGetTile(4, 4)->weight, 2);
	TestFalse(TEXT("Negative id refused"), field.DefineTerrain(Terrain(-1)));
	return true;
}

SPATIAL_TEST(Core, B24_UnitsByCellAndRegion)
{
	FBattlefield field = Field();
	field.RegisterUnit(Unit(1, 1, 1));
	field.RegisterUnit(Unit(2, 8, 8, ETeams::Enemy));
	FRegionReport report;
	field.GetRegion(0, {2, 2}, {0, 0}, report);
	TestEqual(TEXT("Cells"), report.spots.size(), size_t{9});
	TestEqual(TEXT("One unit"), report.units.size(), size_t{1});
	field.GetRegion(3, {0, 0}, {9, 9}, report);
	TestTrue(TEXT("Bad layer is empty"), report.spots.empty() && report.units.empty());
	return true;
}

SPATIAL_TEST(Core, B25_StateStaysConsistent)
{
	FBattlefield field = Field();
	TestTrue(TEXT("Register"), field.RegisterUnit(Unit(1, 0, 0)));
	TestFalse(TEXT("Duplicate id"), field.RegisterUnit(Unit(1, 5, 5)));
	TestFalse(TEXT("Id zero"), field.RegisterUnit(Unit(0, 5, 5)));
	TestFalse(TEXT("Occupied"), field.RegisterUnit(Unit(2, 0, 0)));
	TestFalse(TEXT("Move outside"), field.MoveUnit(1, {0, -1, 0}));
	field.MoveUnit(1, {0, 3, 3});
	TestEqual(TEXT("Old cell free"), field.GetUnitAt({0, 0, 0}), 0u);
	TestTrue(TEXT("Remove"), field.RemoveUnit(1));
	TestFalse(TEXT("Remove twice"), field.RemoveUnit(1));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Core, B33_FourAndEightNeighbours)
{
	const FBattlefield field = Field();
	std::vector<FSpot> out;
	field.GetNeighbours({0, 5, 5}, EAdjacency::Four, out);
	TestEqual(TEXT("Four"), out.size(), size_t{4});
	field.GetNeighbours({0, 5, 5}, EAdjacency::Eight, out);
	TestEqual(TEXT("Eight"), out.size(), size_t{8});
	field.GetNeighbours({0, 0, 0}, EAdjacency::Eight, out);
	TestEqual(TEXT("Corner"), out.size(), size_t{3});
	return true;
}

SPATIAL_TEST(Core, B34_RegionReportsTerrainAndUnits)
{
	FBattlefield field = Field();
	field.DefineTerrain(Terrain(2));
	field.SetTerrain({0, 1, 0}, 2);
	field.RegisterUnit(Unit(9, 0, 0));
	FRegionReport report;
	field.GetRegion(0, {0, 0}, {1, 1}, report);
	TestEqual(TEXT("Terrain kinds"), report.terrainIds.size(), size_t{2});
	TestEqual(TEXT("Unit id"), report.units.front(), 9u);
	return true;
}

SPATIAL_TEST(Core, B35_DistanceMetrics)
{
	TestEqual(TEXT("Manhattan"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Manhattan), 7.0);
	TestEqual(TEXT("Chebyshev"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Chebyshev), 4.0);
	TestEqual(TEXT("Euclidean"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Euclidean), 5.0);
	FBattlefield field = Field();
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 3, 4));
	TestEqual(TEXT("Between units"), field.GetUnitDistance(1, 2, EDistanceMetric::Euclidean), 5.0);
	TestEqual(TEXT("Unknown unit"), field.GetUnitDistance(1, 7, EDistanceMetric::Euclidean), -1.0);
	return true;
}

SPATIAL_TEST(Core, B37_AreaShapes)
{
	const FGrid grid(11, 11);
	std::vector<Coord> out;
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Manhattan, out);
	TestEqual(TEXT("Diamond"), out.size(), size_t{13});
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Chebyshev, out);
	TestEqual(TEXT("Square"), out.size(), size_t{25});
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Euclidean, out);
	TestEqual(TEXT("Disc"), out.size(), size_t{13});
	FGridShapes::Radius(grid, {0, 0}, 2000000000, EDistanceMetric::Manhattan, out);
	TestEqual(TEXT("Huge radius is the grid"), out.size(), size_t{121});
	FGridShapes::Line(grid, {0, 0}, {4, 2}, out);
	TestEqual(TEXT("Line cells"), out.size(), size_t{5});
	TestTrue(TEXT("Line ends"), out.front() == Coord{0, 0} && out.back() == Coord{4, 2});
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 45.0, out);
	TestEqual(TEXT("Cone"), out.size(), size_t{4});
	FGridShapes::Cone(grid, {5, 5}, {0, 0}, 2, 45.0, out);
	TestTrue(TEXT("No direction"), out.empty());
	return true;
}

SPATIAL_TEST(Core, B38_NearestUnits)
{
	FBattlefield field = Field();
	field.RegisterUnit(Unit(3, 5, 0));
	field.RegisterUnit(Unit(1, 2, 0, ETeams::Enemy));
	field.RegisterUnit(Unit(2, 0, 2, ETeams::Enemy));
	std::vector<uint32> out;
	field.GetNearestUnits({0, 0, 0}, 2, EDistanceMetric::Manhattan, AllTeams, out);
	TestTrue(TEXT("Ties by id"), out == std::vector<uint32>{1, 2});
	field.GetNearestUnits({0, 0, 0}, 5, EDistanceMetric::Manhattan, ETeams::Player, out);
	TestTrue(TEXT("Team filter"), out == std::vector<uint32>{3});
	field.GetUnitsInRadius({0, 0, 0}, 2, EDistanceMetric::Manhattan, out);
	TestEqual(TEXT("In radius"), out.size(), size_t{2});
	return true;
}

SPATIAL_TEST(Core, B39_SpatialRelations)
{
	FBattlefield field = Field();
	field.RegisterUnit(Unit(1, 2, 2));
	field.RegisterUnit(Unit(2, 3, 3));
	field.RegisterUnit(Unit(3, 7, 2));
	TestFalse(TEXT("Diagonal is not 4-adjacent"), field.AreAdjacent(1, 2, EAdjacency::Four));
	TestTrue(TEXT("Diagonal is 8-adjacent"), field.AreAdjacent(1, 2, EAdjacency::Eight));
	TestTrue(TEXT("Same row"), field.AreAligned(1, 3));
	TestFalse(TEXT("Not aligned"), field.AreAligned(2, 3));
	TestTrue(TEXT("Overlap"), field.Overlaps(1, {{0, 2, 2}}));
	TestFalse(TEXT("No overlap"), field.Overlaps(1, {{0, 4, 4}}));
	return true;
}

SPATIAL_TEST(Core, B55_ChangeNotices)
{
	FBattlefield field = Field();
	field.DefineTerrain(Terrain(1));
	std::vector<EBattlefieldChange> seen;
	const int32 handle = field.Subscribe([&](const FBattlefieldChange& change) { seen.push_back(change.type); });
	field.SetTerrain({0, 0, 0}, 1);
	field.RegisterUnit(Unit(1, 1, 1));
	field.MoveUnit(1, {0, 2, 2});
	field.MoveUnit(1, {0, 99, 99});
	field.RemoveUnit(1);
	field.Reset();
	TestTrue(TEXT("In order, nothing for a refused move"), seen == std::vector<EBattlefieldChange>{
		         EBattlefieldChange::Terrain, EBattlefieldChange::UnitRegistered, EBattlefieldChange::UnitMoved,
		         EBattlefieldChange::UnitRemoved, EBattlefieldChange::Reset
	         });
	field.Unsubscribe(handle);
	field.Reset();
	TestEqual(TEXT("Silent after unsubscribe"), seen.size(), size_t{5});
	return true;
}

SPATIAL_TEST(Core, B01_AdoptedGridWithTagsIsValid)
{
	FGrid grid(3, 3);
	grid.SetTile(1, 1, 2, 9);
	FBattlefield field(grid);
	TestTrue(TEXT("Consistent"), Consistent(field));
	TestNotNull(TEXT("Tag is a known terrain"), field.FindTerrain(9));
	TestTrue(TEXT("Tag can be painted elsewhere"), field.SetTerrain({0, 0, 0}, 9));
	TestEqual(TEXT("Same weight"), field.GetGrid()->TryGetTile(0, 0)->weight, 2);
	return true;
}

SPATIAL_TEST(Core, B19_MultiCellRecordIsTracked)
{
	FBattlefield field = Field();
	FUnitRecord tank = Unit(1, 2, 2);
	tank.footprint = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
	TestTrue(TEXT("Registered"), field.RegisterUnit(tank));
	TestEqual(TEXT("Far corner held"), field.GetUnitAt({0, 3, 3}), 1u);
	TestTrue(TEXT("May overlap itself when moving"), field.MoveUnit(1, {0, 3, 3}));
	TestEqual(TEXT("Old corner free"), field.GetUnitAt({0, 2, 2}), 0u);
	TestFalse(TEXT("Partly outside"), field.MoveUnit(1, {0, 9, 9}));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Core, B25_ExtremeCoordinatesAreRefused)
{
	FBattlefield field = Field();
	FUnitRecord unit = Unit(1, 2147483647, 0);
	unit.footprint = {{2147483647, 0}};
	TestFalse(TEXT("Huge origin and offset"), field.RegisterUnit(unit));
	return true;
}

SPATIAL_TEST(Core, B06_AssignmentIsIndependent)
{
	FBattlefield original = Field();
	original.RegisterUnit(Unit(1, 1, 1));
	FBattlefield copy;
	copy = original;
	copy.RemoveUnit(1);
	TestEqual(TEXT("Original keeps the unit"), original.GetUnitAt({0, 1, 1}), 1u);
	copy.Reset();
	TestEqual(TEXT("Initial state came along"), copy.GetWidth(), 10);
	return true;
}

SPATIAL_TEST(Core, B55_ListenerMayUnsubscribeItself)
{
	FBattlefield field = Field();
	int32 calls = 0;
	int32 handle = 0;
	handle = field.Subscribe([&](const FBattlefieldChange&)
	{
		++calls;
		field.Unsubscribe(handle);
	});
	field.Reset();
	field.Reset();
	TestEqual(TEXT("Called once"), calls, 1);
	return true;
}

SPATIAL_TEST(Core, B37_ConeExtremesAndFarLine)
{
	const FGrid grid(11, 11);
	std::vector<Coord> out;
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 180.0, out);
	TestEqual(TEXT("Half angle 180 is the disc without the origin"), out.size(), size_t{12});
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 0.0, out);
	TestEqual(TEXT("Zero angle is a ray"), out.size(), size_t{2});
	FGridShapes::Line(grid, {0, 0}, {1000000, 0}, out);
	TestTrue(TEXT("Too far apart is empty"), out.empty());
	return true;
}

SPATIAL_TEST(Core, B38_NearestLayerAndCount)
{
	FBattlefield field = Field();
	field.RegisterUnit(Unit(1, 1, 0));
	std::vector<uint32> out;
	field.GetNearestUnits({1, 0, 0}, 3, EDistanceMetric::Manhattan, AllTeams, out);
	TestTrue(TEXT("Other layer"), out.empty());
	field.GetNearestUnits({0, 0, 0}, 0, EDistanceMetric::Manhattan, AllTeams, out);
	TestTrue(TEXT("Count zero"), out.empty());
	return true;
}
