// Phase 6 of docs/features/37: layers, floors and links.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	FLayerConfig Roof(float height = 3.0f)
	{
		FLayerConfig layer;
		layer.name = "roof";
		layer.kind = ELayerKind::Rooftop;
		layer.baseHeight = height;
		layer.surface = {{2, 0}, {3, 0}, {4, 0}};
		return layer;
	}
}

SPATIAL_TEST(Layers, B04_SeveralKindsOfLayer)
{
	FBattlefield field = Field(5, 1);
	TestEqual(TEXT("Roof"), field.AddLayer(Roof()), 1);
	FLayerConfig tunnel;
	tunnel.name = "tunnel";
	tunnel.kind = ELayerKind::Underground;
	tunnel.baseHeight = -3.0f;
	tunnel.surface = {{2, 0}};
	TestEqual(TEXT("Tunnel"), field.AddLayer(tunnel), 2);
	TestTrue(TEXT("Kind"), field.GetLayerKind(2) == ELayerKind::Underground);
	TestEqual(TEXT("Name"), field.GetLayerName(1), std::string("roof"));
	TestTrue(TEXT("Floor where listed"), field.HasSurface({1, 2, 0}));
	TestFalse(TEXT("Empty elsewhere"), field.HasSurface({1, 0, 0}));
	TestFalse(TEXT("Nobody floats"), field.RegisterUnit(Unit(1, 0, 0, ETeams::Player, 1)));
	tunnel.surface = {{9, 9}};
	TestEqual(TEXT("Outside refused"), field.AddLayer(tunnel), -1);
	TestEqual(TEXT("Three layers"), field.GetLayerCount(), 3);
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Layers, B22_UnitsChangeLayer)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	field.RegisterUnit(Unit(1, 0, 0));
	TestTrue(TEXT("Placed upstairs"), field.MoveUnit(1, {1, 2, 0}));
	TestEqual(TEXT("Ground freed"), field.GetUnitAt({0, 0, 0}), 0u);
	TestEqual(TEXT("On the roof"), field.GetUnitAt({1, 2, 0}), 1u);
	TestEqual(TEXT("Below is free"), field.GetUnitAt({0, 2, 0}), 0u);
	TestTrue(TEXT("Someone under them"), field.RegisterUnit(Unit(2, 2, 0)));
	TestEqual(TEXT("Three units of height apart"), field.GetUnitElevationDelta(1, 2), 3.0f);
	return true;
}

SPATIAL_TEST(Layers, B22_PathsUseLinks)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	field.RegisterUnit(Unit(1, 0, 0));
	FPathResult path;
	TestFalse(TEXT("No stairs yet"), field.FindPath(1, {1, 4, 0}, FMoveRules{}, path));
	TestTrue(TEXT("Stairs"), field.AddLink({{0, 1, 0}, {1, 2, 0}, 2.0f, false}));
	TestTrue(TEXT("Found"), field.FindPath(1, {1, 4, 0}, FMoveRules{}, path));
	TestEqual(TEXT("1 + 2 + 2"), path.cost, 5.0f);
	TestTrue(TEXT("Both ways"), field.MoveUnit(1, {1, 2, 0}) && field.CanStep(1, {0, 1, 0}, FMoveRules{}));
	return true;
}

SPATIAL_TEST(Layers, B22_OneWayAndRemovedLinks)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	field.RegisterUnit(Unit(1, 2, 0, ETeams::Player, 1));
	field.AddLink({{1, 2, 0}, {0, 1, 0}, 1.0f, true});
	TestTrue(TEXT("Jump down"), field.CanStep(1, {0, 1, 0}, FMoveRules{}));
	field.MoveUnit(1, {0, 1, 0});
	TestFalse(TEXT("Not back up"), field.CanStep(1, {1, 2, 0}, FMoveRules{}));
	TestTrue(TEXT("Removed"), field.RemoveLink({1, 2, 0}, {0, 1, 0}));
	TestFalse(TEXT("Twice"), field.RemoveLink({1, 2, 0}, {0, 1, 0}));
	TestFalse(TEXT("End without floor"), field.AddLink({{0, 0, 0}, {1, 0, 0}, 1.0f, false}));
	TestFalse(TEXT("Free of charge"), field.AddLink({{0, 0, 0}, {0, 4, 0}, 0.0f, false}));
	return true;
}

SPATIAL_TEST(Layers, G22_SurfacesStack)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	const std::vector<FSurface> surfaces = field.GetSurfacesAt(2, 0);
	TestEqual(TEXT("Two floors"), surfaces.size(), size_t{2});
	TestEqual(TEXT("Lowest first"), surfaces.front().layer, 0);
	TestEqual(TEXT("Upper height"), surfaces.back().height, 3.0f);
	TestEqual(TEXT("One floor elsewhere"), field.GetSurfacesAt(0, 0).size(), size_t{1});
	return true;
}

SPATIAL_TEST(Layers, G23_SurfacesAreTold)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof(-2.0f));
	const std::vector<FSurface> surfaces = field.GetSurfacesAt(3, 0);
	TestEqual(TEXT("Below comes first"), surfaces.front().layer, 1);
	TestTrue(TEXT("Its kind"), surfaces.front().kind == ELayerKind::Rooftop);
	TestTrue(TEXT("Floor can go"), field.SetSurface({1, 3, 0}, false));
	TestEqual(TEXT("One left"), field.GetSurfacesAt(3, 0).size(), size_t{1});
	field.RegisterUnit(Unit(1, 2, 0, ETeams::Player, 1));
	TestFalse(TEXT("Not from under a unit"), field.SetSurface({1, 2, 0}, false));
	return true;
}

SPATIAL_TEST(Layers, B22_HeightRulesWorkOnRaisedLayers)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	field.RegisterUnit(Unit(1, 2, 0, ETeams::Player, 1));
	FMoveRules rules;
	rules.maxStepUp = 0.5f;
	rules.maxDrop = 0.5f;
	TestTrue(TEXT("Level roof"), field.CanStep(1, {1, 3, 0}, rules));
	TestTrue(TEXT("Sight along the roof"), field.HasLineOfSight({1, 2, 0}, {1, 4, 0}));
	TestFalse(TEXT("None between layers"), field.HasLineOfSight({1, 2, 0}, {0, 4, 0}));
	return true;
}

SPATIAL_TEST(Layers, B22_HolesAreOpenAir)
{
	FBattlefield field = Field(5, 1);
	field.AddLayer(Roof());
	TestTrue(TEXT("Hole made"), field.SetSurface({1, 3, 0}, false));
	TestTrue(TEXT("Seen across"), field.HasLineOfSight({1, 2, 0}, {1, 4, 0}, 0.0f, 0.0f));
	TestTrue(TEXT("No cover from nothing"), field.GetSideCover({1, 2, 0}, EDirection::East) == ECover::None);
	return true;
}

SPATIAL_TEST(Layers, B22_LinkLimitsAndCosts)
{
	FBattlefield field = Field(5, 1);
	field.DefineTerrain(Terrain(1, 2));
	field.AddLayer(Roof());
	field.SetTerrain({1, 2, 0}, 1);
	field.RegisterUnit(Unit(1, 1, 0));
	field.AddLink({{0, 1, 0}, {1, 2, 0}, 1.0f, false});
	FPathResult path;
	TestFalse(TEXT("Over budget"), field.FindPath(1, {1, 2, 0}, FMoveRules{}, path, 2.0f));
	TestTrue(TEXT("Link plus ground"), field.FindPath(1, {1, 2, 0}, FMoveRules{}, path, 3.0f));
	field.RegisterUnit(Unit(2, 2, 0, ETeams::Player, 1));
	TestFalse(TEXT("Occupied top"), field.CanStep(1, {1, 2, 0}, FMoveRules{}));
	field.RemoveUnit(2);
	field.SetSurface({1, 2, 0}, false);
	TestEqual(TEXT("Link goes with the floor"), field.GetLinks().size(), size_t{0});
	TestFalse(TEXT("No way up"), field.CanStep(1, {1, 2, 0}, FMoveRules{}));
	return true;
}

SPATIAL_TEST(Layers, B04_ConfigLoadsLayers)
{
	FBattlefieldConfig config;
	config.width = 5;
	config.height = 1;
	config.layers = {Roof()};
	config.links = {{{0, 1, 0}, {1, 2, 0}, 1.0f, false}};
	config.units = {Unit(1, 3, 0, ETeams::Player, 1)};
	FBattlefield field;
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	TestEqual(TEXT("Link"), field.GetLinks().size(), size_t{1});
	config.links = {{{0, 0, 0}, {1, 0, 0}, 1.0f, false}};
	TestFalse(TEXT("Bad link"), FBattlefield::Load(config, field));
	return true;
}
