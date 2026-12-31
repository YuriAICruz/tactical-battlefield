// Phase 2 of docs/features/37: deployment zones and restricted areas.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	FDeploymentZone Zone(int32 id, ETeams teams, std::vector<FGrid::FGridCoordinate> cells)
	{
		FDeploymentZone zone;
		zone.id = id;
		zone.teams = teams;
		zone.cells = std::move(cells);
		return zone;
	}

	FRestrictedArea Restriction(int32 id, std::vector<FGrid::FGridCoordinate> cells, bool blocksPosition)
	{
		FRestrictedArea area;
		area.id = id;
		area.cells = std::move(cells);
		area.blocksPosition = blocksPosition;
		return area;
	}
}

SPATIAL_TEST(Zones, B26_RegisterForTeams)
{
	FBattlefield field = Field();
	TestTrue(TEXT("Added"), field.AddZone(Zone(1, ETeams::Player, {{0, 0}, {1, 0}})));
	TestFalse(TEXT("Used id"), field.AddZone(Zone(1, ETeams::Enemy, {{5, 5}})));
	TestFalse(TEXT("No team"), field.AddZone(Zone(2, ETeams::Null, {{5, 5}})));
	TestFalse(TEXT("No cells"), field.AddZone(Zone(2, ETeams::Enemy, {})));
	TestTrue(TEXT("By team"), field.GetZonesOfTeam(ETeams::Player) == std::vector<int32>{1});
	TestTrue(TEXT("By spot"), field.GetZonesAt({0, 1, 0}) == std::vector<int32>{1});
	TestTrue(TEXT("Removed"), field.RemoveZone(1));
	TestNull(TEXT("Gone"), field.GetZone(1));
	TestFalse(TEXT("Twice"), field.RemoveZone(1));
	return true;
}

SPATIAL_TEST(Zones, B27_BoundariesAreChecked)
{
	FBattlefield field = Field(4, 4);
	TestFalse(TEXT("Past the edge"), field.AddZone(Zone(1, ETeams::Player, {{3, 3}, {4, 3}})));
	TestFalse(TEXT("Negative"), field.AddZone(Zone(1, ETeams::Player, {{-1, 0}})));
	FDeploymentZone upstairs = Zone(1, ETeams::Player, {{0, 0}});
	upstairs.layer = 1;
	TestFalse(TEXT("Unknown layer"), field.AddZone(upstairs));
	TestNull(TEXT("Nothing stored"), field.GetZone(1));
	return true;
}

SPATIAL_TEST(Zones, B28_PositionValidation)
{
	FBattlefield field = Field(6, 6);
	field.DefineTerrain(Terrain(1, -1));
	field.SetTerrain({0, 1, 0}, 1);
	field.AddZone(Zone(1, ETeams::Player, {{0, 0}, {1, 0}, {2, 0}, {3, 0}}));
	field.AddRestriction(Restriction(1, {{3, 0}}, false));
	TestTrue(TEXT("Ok"), field.CheckDeployment(Unit(1, 0, 0)) == EDeployResult::Ok);
	TestTrue(TEXT("Impassable"), field.CheckDeployment(Unit(1, 1, 0)) == EDeployResult::Impassable);
	TestTrue(TEXT("Restricted"), field.CheckDeployment(Unit(1, 3, 0)) == EDeployResult::Restricted);
	TestTrue(TEXT("Outside"), field.CheckDeployment(Unit(1, 0, 9)) == EDeployResult::OutOfBounds);
	TestTrue(TEXT("No zone"), field.CheckDeployment(Unit(1, 4, 4)) == EDeployResult::OutsideZone);
	TestTrue(TEXT("Other team"), field.CheckDeployment(Unit(1, 0, 0, ETeams::Enemy)) == EDeployResult::OutsideZone);
	TestTrue(TEXT("Deploys"), field.Deploy(Unit(1, 0, 0)));
	TestTrue(TEXT("Id in use"), field.CheckDeployment(Unit(1, 2, 0)) == EDeployResult::InvalidUnit);
	TestTrue(TEXT("Taken"), field.CheckDeployment(Unit(2, 0, 0)) == EDeployResult::Occupied);
	return true;
}

SPATIAL_TEST(Zones, B29_SeveralZonesAndTeams)
{
	FBattlefield field = Field();
	field.AddZone(Zone(1, ETeams::Player, {{0, 0}}));
	field.AddZone(Zone(2, ETeams::Player, {{0, 9}}));
	field.AddZone(Zone(3, ETeams::Enemy, {{9, 9}}));
	TestEqual(TEXT("Two for the player"), field.GetZonesOfTeam(ETeams::Player).size(), size_t{2});
	TestTrue(TEXT("Second zone usable"), field.Deploy(Unit(1, 0, 9)));
	TestTrue(TEXT("Enemy zone"), field.Deploy(Unit(2, 9, 9, ETeams::Enemy)));
	return true;
}

SPATIAL_TEST(Zones, B30_OverlapRules)
{
	FBattlefield field = Field();
	field.AddZone(Zone(1, ETeams::Player, {{1, 1}, {2, 1}}));
	TestTrue(TEXT("Allowed by default"), field.AddZone(Zone(2, ETeams::Enemy, {{2, 1}, {3, 1}})));
	TestTrue(TEXT("Reported"), field.GetZoneOverlap(1, 2) == std::vector<FSpot>{{0, 2, 1}});
	field.RemoveZone(2);
	field.SetZoneOverlapRule(EZoneOverlap::RejectDifferentTeams);
	TestFalse(TEXT("Other team refused"), field.AddZone(Zone(2, ETeams::Enemy, {{2, 1}})));
	TestTrue(TEXT("Same team allowed"), field.AddZone(Zone(2, ETeams::Player, {{2, 1}})));
	field.SetZoneOverlapRule(EZoneOverlap::Reject);
	TestFalse(TEXT("Nobody may overlap"), field.AddZone(Zone(3, ETeams::Player, {{1, 1}})));
	return true;
}

SPATIAL_TEST(Zones, B31_RestrictedAreas)
{
	FBattlefield field = Field();
	field.RegisterUnit(Unit(1, 5, 5));
	TestFalse(TEXT("Unit inside"), field.AddRestriction(Restriction(1, {{5, 5}}, true)));
	TestTrue(TEXT("Deployment only is fine"), field.AddRestriction(Restriction(1, {{5, 5}}, false)));
	TestTrue(TEXT("Hard area"), field.AddRestriction(Restriction(2, {{6, 5}}, true)));
	TestFalse(TEXT("Cannot move in"), field.MoveUnit(1, {0, 6, 5}));
	TestFalse(TEXT("Cannot register in"), field.RegisterUnit(Unit(2, 6, 5)));
	TestTrue(TEXT("Removed"), field.RemoveRestriction(2));
	TestTrue(TEXT("Now it can"), field.MoveUnit(1, {0, 6, 5}));
	TestFalse(TEXT("Outside refused"), field.AddRestriction(Restriction(3, {{10, 0}}, false)));
	return true;
}

SPATIAL_TEST(Zones, B32_OccupancyTracking)
{
	FBattlefield field = Field();
	field.AddZone(Zone(1, ETeams::Player, {{0, 0}, {1, 0}, {2, 0}}));
	std::vector<FSpot> free;
	std::vector<FSpot> occupied;
	field.Deploy(Unit(1, 1, 0));
	TestTrue(TEXT("Known zone"), field.GetZoneOccupancy(1, free, occupied));
	TestEqual(TEXT("Free"), free.size(), size_t{2});
	TestTrue(TEXT("Occupied"), occupied == std::vector<FSpot>{{0, 1, 0}});
	field.RemoveUnit(1);
	field.GetZoneOccupancy(1, free, occupied);
	TestEqual(TEXT("All free again"), free.size(), size_t{3});
	TestFalse(TEXT("Unknown zone"), field.GetZoneOccupancy(9, free, occupied));
	return true;
}

SPATIAL_TEST(Zones, B27_DuplicateCellsAndEmptyRulesRefused)
{
	FBattlefield field = Field();
	TestFalse(TEXT("Duplicate cell"), field.AddZone(Zone(1, ETeams::Player, {{1, 1}, {1, 1}})));
	FRestrictedArea nothing = Restriction(1, {{1, 1}}, false);
	nothing.blocksDeployment = false;
	TestFalse(TEXT("Area that blocks nothing"), field.AddRestriction(nothing));
	TestFalse(TEXT("Removing a missing area"), field.RemoveRestriction(5));
	return true;
}

SPATIAL_TEST(Zones, B28_UntrustedRecords)
{
	FBattlefield field = Field(4, 4);
	field.AddZone(Zone(1, ETeams::Player, {{0, 0}, {1, 0}}));
	FUnitRecord far = Unit(1, 2147483647, 0);
	far.footprint = {{-2147483647, 0}};
	TestTrue(TEXT("Far values"), field.CheckDeployment(far) == EDeployResult::OutOfBounds);
	TestTrue(TEXT("Bad layer"),
	         field.CheckDeployment(Unit(1, 0, 0, ETeams::Player, 3)) == EDeployResult::OutOfBounds);
	TestTrue(TEXT("No team"), field.CheckDeployment(Unit(1, 0, 0, ETeams::Null)) == EDeployResult::OutsideZone);
	FUnitRecord wide = Unit(1, 1, 0);
	wide.footprint = {{0, 0}, {1, 0}};
	TestTrue(TEXT("Sticks out of the zone"), field.CheckDeployment(wide) == EDeployResult::OutsideZone);
	wide.origin.x = 0;
	TestTrue(TEXT("Fits"), field.CheckDeployment(wide) == EDeployResult::Ok);
	return true;
}

SPATIAL_TEST(Zones, B31_NoticesResetAndBadConfig)
{
	FBattlefield field = Field();
	std::vector<EBattlefieldChange> seen;
	field.Subscribe([&](const FBattlefieldChange& change) { seen.push_back(change.type); });
	field.AddZone(Zone(1, ETeams::Player, {{0, 0}}));
	field.AddRestriction(Restriction(1, {{1, 1}}, true));
	TestTrue(TEXT("Notices"), seen == std::vector<EBattlefieldChange>{
		         EBattlefieldChange::Zone, EBattlefieldChange::Restriction
	         });
	field.Reset();
	TestNull(TEXT("Zone gone after reset"), field.GetZone(1));
	TestFalse(TEXT("Area gone after reset"), field.IsRestricted({0, 1, 1}, false));
	FBattlefieldConfig config;
	config.width = 3;
	config.height = 3;
	config.restrictions = {Restriction(1, {{1, 1}}, true)};
	config.units = {Unit(1, 1, 1)};
	TestFalse(TEXT("Unit inside a blocking area"), FBattlefield::Load(config, field));
	config.restrictions = {Restriction(0, {{1, 1}}, true)};
	config.units.clear();
	TestFalse(TEXT("Bad area"), FBattlefield::Load(config, field));
	return true;
}

SPATIAL_TEST(Zones, B26_ConfigLoadsZonesAndAreas)
{
	FBattlefieldConfig config;
	config.width = 4;
	config.height = 4;
	config.zones = {Zone(1, ETeams::Player, {{0, 0}})};
	config.restrictions = {Restriction(1, {{1, 1}}, true)};
	FBattlefield field;
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	TestNotNull(TEXT("Zone"), field.GetZone(1));
	TestTrue(TEXT("Area"), field.IsRestricted({0, 1, 1}, false));
	config.zones = {Zone(1, ETeams::Player, {{9, 9}})};
	TestFalse(TEXT("Bad zone"), FBattlefield::Load(config, field));
	return true;
}
