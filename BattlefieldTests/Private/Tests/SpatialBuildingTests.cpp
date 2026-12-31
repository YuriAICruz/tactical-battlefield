// Phase 11 of docs/features/37: foundations, ramps, stairs and buildings.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	// An 8x8 field whose columns x >= 5 are two units up.
	FBattlefield Land()
	{
		FBattlefield field = Field(8, 8);
		FHeightMap heights = *field.GetHeights();
		for (int32 y = 0; y <= 8; ++y)
		{
			for (int32 x = 5; x <= 8; ++x)
			{
				heights.SetCorner(x, y, 2);
			}
		}
		field.SetHeights(0, heights);
		return field;
	}

	std::vector<FGrid::FGridCoordinate> Square(int32 x0, int32 y0, int32 size)
	{
		std::vector<FGrid::FGridCoordinate> cells;
		for (int32 y = y0; y < y0 + size; ++y)
		{
			for (int32 x = x0; x < x0 + size; ++x)
			{
				cells.push_back({x, y});
			}
		}
		return cells;
	}

	FFoundation Slab(int32 id, int32 x, int32 y, float elevation)
	{
		FFoundation foundation;
		foundation.id = id;
		foundation.cells = Square(x, y, 2);
		foundation.elevation = elevation;
		return foundation;
	}
}

SPATIAL_TEST(Buildings, C76_C79_PlacementLevelsTheGround)
{
	FBattlefield field = Land();
	TestTrue(TEXT("Added"), field.AddFoundation(Slab(1, 4, 2, 1.0f)));
	TestEqual(TEXT("Levelled"), field.GetElevation({0, 4, 2}), 1.0f);
	TestEqual(TEXT("Both cells"), field.GetElevation({0, 5, 3}), 1.0f);
	TestFalse(TEXT("Used id"), field.AddFoundation(Slab(1, 0, 0, 0.0f)));
	TestFalse(TEXT("Overlap"), field.AddFoundation(Slab(2, 5, 3, 1.0f)));
	TestFalse(TEXT("Outside"), field.AddFoundation(Slab(3, 7, 7, 0.0f)));
	const std::vector<int16> levelled = field.GetHeights()->GetCorners();
	TestFalse(TEXT("Would break the neighbour"), field.AddFoundation(Slab(4, 2, 2, 3.0f)));
	TestTrue(TEXT("Nothing changed by the refusal"), field.GetHeights()->GetCorners() == levelled);
	TestTrue(TEXT("Removed"), field.RemoveFoundation(1));
	TestEqual(TEXT("Low corner is back"), static_cast<int32>(field.GetHeights()->GetCorner(4, 2)), 0);
	TestEqual(TEXT("High corner is back"), static_cast<int32>(field.GetHeights()->GetCorner(5, 2)), 2);
	return true;
}

SPATIAL_TEST(Buildings, C76_RefusalsChangeNothing)
{
	FBattlefield field = Land();
	field.AddFoundation(Slab(1, 4, 2, 1.0f));
	const std::vector<int16> before = field.GetHeights()->GetCorners();
	TestFalse(TEXT("Would break the neighbour"), field.AddFoundation(Slab(2, 2, 2, 3.0f)));
	TestTrue(TEXT("Ground as before"), field.GetHeights()->GetCorners() == before);
	TestTrue(TEXT("Not stored"), field.GetFoundation(2) == nullptr);
	field.RegisterUnit(Unit(1, 0, 5));
	TestFalse(TEXT("A unit is there"), field.AddFoundation(Slab(3, 0, 5, 0.0f)));
	TestTrue(TEXT("Taken"), field.CheckBuilding({3, Square(0, 5, 2)}) == EBuildingResult::Taken);
	TestFalse(TEXT("Floor under a foundation stays"), field.SetSurface({0, 4, 2}, false));
	field.AddRamp({1, ERampKind::Ramp, {0, 1, 7}, {0, 6, 7}});
	TestFalse(TEXT("Floor at a ramp stays"), field.SetSurface({0, 1, 7}, false));
	field.RemoveRamp(1);
	TestTrue(TEXT("Then it can go"), field.SetSurface({0, 1, 7}, false));
	return true;
}

SPATIAL_TEST(Buildings, C83_OldProblemsDoNotBlockNewWork)
{
	FBattlefield field = Land();
	FEnvironmentObject table;
	table.id = 1;
	table.origin = {0, 0, 0};
	table.maxSlope = 0.0f;
	field.AddObject(table);
	FHeightMap heights = *field.GetHeights();
	heights.SetCorner(0, 0, 3);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Elsewhere"), field.AddFoundation(Slab(1, 2, 4, 1.0f)));
	TestTrue(TEXT("Can move"), field.SetFoundationElevation(1, 2.0f));
	return true;
}

SPATIAL_TEST(Buildings, C77_KeepFollowsTheGroundWithALevelTop)
{
	FBattlefield field = Land();
	FFoundation slab = Slab(1, 4, 2, 2.0f);
	slab.terrain = EFoundationTerrain::Keep;
	TestTrue(TEXT("Added"), field.AddFoundation(slab));
	FFoundationInfo info;
	TestTrue(TEXT("Info"), field.GetFoundationInfo(1, info));
	TestEqual(TEXT("Top"), info.top, 2.0f);
	TestEqual(TEXT("Deepest skirt"), info.top - info.lowestGround, 2.0f);
	TestEqual(TEXT("Ground untouched"), field.GetElevation({0, 4, 2}), 1.0f);
	TestTrue(TEXT("Raise it alone"), field.SetFoundationElevation(1, 4.0f));
	TestEqual(TEXT("Ground still untouched"), field.GetElevation({0, 4, 2}), 1.0f);
	TestFalse(TEXT("Below the ground"), field.SetFoundationElevation(1, 1.0f));
	TestEqual(TEXT("Unchanged"), field.GetFoundation(1)->elevation, 4.0f);
	return true;
}

SPATIAL_TEST(Buildings, C78_C79_ElevationAndBlending)
{
	FBattlefield field = Field(8, 8);
	FFoundation slab = Slab(1, 3, 3, 3.0f);
	slab.terrain = EFoundationTerrain::LevelAndBlend;
	slab.blend = 2;
	TestTrue(TEXT("Added"), field.AddFoundation(slab));
	TestEqual(TEXT("On top"), field.GetElevation({0, 3, 3}), 3.0f);
	TestEqual(TEXT("First ring"), static_cast<int32>(field.GetHeights()->GetCorner(2, 3)), 2);
	TestEqual(TEXT("Second ring"), static_cast<int32>(field.GetHeights()->GetCorner(1, 3)), 1);
	TestEqual(TEXT("Far ground"), field.GetElevation({0, 7, 7}), 0.0f);
	TestTrue(TEXT("Lower"), field.SetFoundationElevation(1, 1.0f));
	TestEqual(TEXT("Moved"), field.GetElevation({0, 4, 4}), 1.0f);
	return true;
}

SPATIAL_TEST(Buildings, C86_SuggestedElevation)
{
	FBattlefield field = Land();
	const auto cells = Square(4, 0, 2);
	TestEqual(TEXT("Lowest"), field.SuggestFoundationElevation(0, cells, EFoundationFit::Lowest), 0.0f);
	TestEqual(TEXT("Highest"), field.SuggestFoundationElevation(0, cells, EFoundationFit::Highest), 2.0f);
	TestEqual(TEXT("Mean"), field.SuggestFoundationElevation(0, cells, EFoundationFit::Mean), 1.0f);
	TestEqual(TEXT("No cells"), field.SuggestFoundationElevation(0, {}, EFoundationFit::Mean), 0.0f);
	return true;
}

SPATIAL_TEST(Buildings, C80_C81_C82_RampsAndStairs)
{
	FBattlefield field = Land();
	field.RegisterUnit(Unit(1, 2, 0));
	FRamp ramp{1, ERampKind::Ramp, {0, 3, 0}, {0, 5, 0}};
	FRampInfo info;
	TestTrue(TEXT("45 degrees is too steep"), field.CheckRamp(ramp, &info) == ERampResult::TooSteep);
	TestEqual(TEXT("Rise"), info.rise, 2.0f);
	TestEqual(TEXT("Run"), info.run, 2.0f);
	ramp.from = {0, 1, 0};
	TestTrue(TEXT("Longer is fine"), field.CheckRamp(ramp) == ERampResult::Ok);
	TestTrue(TEXT("Flat"), field.CheckRamp({2, ERampKind::Ramp, {0, 0, 0}, {0, 1, 0}}) == ERampResult::NoRise);
	TestTrue(TEXT("No floor"), field.CheckRamp({2, ERampKind::Ramp, {0, 0, 0}, {0, 9, 0}}) == ERampResult::NoFloor);
	TestTrue(TEXT("No id"), field.CheckRamp({0, ERampKind::Ramp, {0, 1, 0}, {0, 5, 0}}) == ERampResult::BadRecord);
	FRamp stairs{2, ERampKind::Stairs, {0, 1, 1}, {0, 5, 1}};
	stairs.maxStepHeight = 0.25f;
	TestTrue(TEXT("Stairs"), field.CheckRamp(stairs, &info) == ERampResult::Ok);
	TestEqual(TEXT("Eight steps"), info.steps, 8);
	TestTrue(TEXT("Added"), field.AddRamp(ramp));
	TestFalse(TEXT("Used id"), field.AddRamp(ramp));
	TestTrue(TEXT("Walkable"), field.MoveUnit(1, {0, 1, 0}) && field.CanStep(1, {0, 5, 0}, FMoveRules{}));
	TestTrue(TEXT("Removed"), field.RemoveRamp(1));
	TestEqual(TEXT("Link gone"), field.GetLinks().size(), size_t{0});
	TestFalse(TEXT("Twice"), field.RemoveRamp(1));
	return true;
}

SPATIAL_TEST(Buildings, C83_C89_TerrainEditsRespectStructures)
{
	FBattlefield field = Land();
	field.AddFoundation(Slab(1, 1, 1, 0.0f));
	field.AddRamp({1, ERampKind::Ramp, {0, 1, 5}, {0, 6, 5}});
	FTerrainEditSession session(*field.GetHeights());
	session.Raise({{1, 1}}, 1);
	const std::vector<FTerrainIssue> issues = field.CheckTerrain(0, session.GetPreview());
	TestTrue(TEXT("Foundation"), issues.size() == 1 && issues.front().kind == ETerrainIssue::FoundationBroken);
	TestFalse(TEXT("Refused"), field.CommitTerrain(0, session));
	session.Cancel();
	session.Raise({{6, 5}}, 10);
	const std::vector<FTerrainIssue> steep = field.CheckTerrain(0, session.GetPreview());
	TestTrue(TEXT("Ramp"), steep.size() == 1 && steep.front().kind == ETerrainIssue::RampTooSteep);
	session.Cancel();
	session.Raise({{0, 7}}, 1);
	TestTrue(TEXT("Elsewhere is free"), field.CommitTerrain(0, session));
	FBattlefield slabbed = Field(4, 4);
	FFoundation slab = Slab(1, 1, 1, 1.0f);
	slab.terrain = EFoundationTerrain::Keep;
	slabbed.AddFoundation(slab);
	FTerrainEditSession up(*slabbed.GetHeights());
	up.Raise({{1, 1}}, 5);
	const std::vector<FTerrainIssue> buried = slabbed.CheckTerrain(0, up.GetPreview());
	TestTrue(TEXT("Buried"), buried.size() == 1 && buried.front().kind == ETerrainIssue::FoundationBuried);
	return true;
}

SPATIAL_TEST(Buildings, C84_C85_FloorsOnAHill)
{
	FBattlefield field = Land();
	FBuilding house{1, Square(4, 4, 2), 3, 3.0f, 1.0f};
	TestTrue(TEXT("Too uneven"), field.CheckBuilding(house) == EBuildingResult::TooUneven);
	TestFalse(TEXT("Refused"), field.AddBuilding(house));
	TestEqual(TEXT("No floors left behind"), field.GetLayerCount(), 1);
	house.maxGroundDifference = 2.0f;
	TestTrue(TEXT("Built"), field.AddBuilding(house));
	TestEqual(TEXT("Ground floor level"), field.GetElevation({0, 4, 4}), 2.0f);
	const int32 top = field.GetBuildingLayer(1, 2);
	TestEqual(TEXT("Two storeys above"), field.GetLayerCount(), 3);
	TestEqual(TEXT("Top floor height"), field.GetElevation({top, 5, 5}), 8.0f);
	TestEqual(TEXT("Unknown floor"), field.GetBuildingLayer(1, 3), -1);
	TestTrue(TEXT("Taken"), field.CheckBuilding({2, Square(4, 4, 1)}) == EBuildingResult::Taken);
	TestTrue(TEXT("Off the map"), field.CheckBuilding({2, Square(7, 7, 2)}) == EBuildingResult::NoFloor);
	TestFalse(TEXT("Foundation in use"), field.RemoveFoundation(1));
	const int32 first = field.GetBuildingLayer(1, 1);
	FRamp stairs{1, ERampKind::Stairs, {0, 2, 4}, {first, 5, 4}};
	stairs.maxSlope = 70.0f;
	TestTrue(TEXT("Stairs up"), field.AddRamp(stairs));
	return true;
}

SPATIAL_TEST(Buildings, C87_C88_EverythingMovesTogether)
{
	FBattlefield field = Field(8, 8);
	TestTrue(TEXT("Built"), field.AddBuilding({1, Square(2, 2, 3), 2}));
	FWallRun walls;
	walls.id = 1;
	for (int32 i = 2; i < 5; ++i)
	{
		walls.segments.push_back({{0, i, 2}, EDirection::North});
	}
	for (int32 i = 2; i < 5; ++i)
	{
		walls.segments.push_back({{0, 4, i}, EDirection::East});
	}
	for (int32 i = 4; i >= 2; --i)
	{
		walls.segments.push_back({{0, i, 4}, EDirection::South});
	}
	for (int32 i = 4; i >= 2; --i)
	{
		walls.segments.push_back({{0, 2, i}, EDirection::West});
	}
	TestTrue(TEXT("Walls"), field.AddWall(walls));
	const int32 upstairs = field.GetBuildingLayer(1, 1);
	FEnvironmentObject lamp;
	lamp.id = 1;
	lamp.origin = {upstairs, 3, 3};
	field.AddObject(lamp);
	TestEqual(TEXT("Room"), field.GetRoom({0, 3, 3}).size(), size_t{9});
	TestTrue(TEXT("Lift the house"), field.SetFoundationElevation(1, 2.0f));
	FObjectPose pose;
	field.GetObjectPose(1, pose);
	TestEqual(TEXT("Upstairs lamp"), pose.elevation, 5.0f);
	TestEqual(TEXT("Wall feet"), field.GetWallGeometry(1).front().baseFrom, 2.0f);
	TestEqual(TEXT("Same room"), field.GetRoom({0, 3, 3}).size(), size_t{9});
	TestEqual(TEXT("Outside is the rest"), field.GetRoom({0, 0, 0}).size(), size_t{55});
	TestTrue(TEXT("No room off the map"), field.GetRoom({0, 9, 9}).empty());
	return true;
}
