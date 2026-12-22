// Phase 10 of docs/features/37: objects and walls on uneven ground.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	FEnvironmentObject Thing(int32 id, int32 x, int32 y)
	{
		FEnvironmentObject object;
		object.id = id;
		object.origin = {0, x, y};
		return object;
	}

	// Cells with x >= 3 are one unit up; column 2 is the 45 degree slope between.
	void Terrace(FBattlefield& field)
	{
		FHeightMap heights = *field.GetHeights();
		for (int32 y = 0; y <= field.GetHeight(); ++y)
		{
			for (int32 x = 3; x <= field.GetWidth(); ++x)
			{
				heights.SetCorner(x, y, 1);
			}
		}
		field.SetHeights(0, heights);
	}

	FWallRun Fence(int32 id, EWallTop top)
	{
		FWallRun wall;
		wall.id = id;
		wall.top = top;
		for (int32 x = 0; x < 5; ++x)
		{
			wall.segments.push_back({{0, x, 1}, EDirection::South});
		}
		return wall;
	}
}

SPATIAL_TEST(Structures, C67_C68_ObjectsFollowTheGround)
{
	FBattlefield field = Field(6, 4);
	TestTrue(TEXT("Added"), field.AddObject(Thing(1, 4, 1)));
	FObjectPose pose;
	TestTrue(TEXT("Pose"), field.GetObjectPose(1, pose));
	TestEqual(TEXT("On flat ground"), pose.elevation, 0.0f);
	FTerrainEditSession session(*field.GetHeights());
	session.Raise({{4, 1}}, 3);
	TestTrue(TEXT("Commit under it"), field.CommitTerrain(0, session));
	field.GetObjectPose(1, pose);
	TestEqual(TEXT("Went up with it"), pose.elevation, 3.0f);
	TestFalse(TEXT("No object"), field.GetObjectPose(9, pose));
	return true;
}

SPATIAL_TEST(Structures, C69_C89_SlopeLimitsBlockEdits)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	FEnvironmentObject statue = Thing(1, 2, 1);
	statue.maxSlope = 10.0f;
	TestFalse(TEXT("Too steep"), field.AddObject(statue));
	statue.maxSlope = 45.0f;
	TestTrue(TEXT("Allowed slope"), field.AddObject(statue));
	FTerrainEditSession session(*field.GetHeights());
	session.Raise({{2, 1}}, 4);
	FTerrainHistory history;
	const std::vector<FTerrainIssue> issues = field.CheckTerrain(0, session.GetPreview());
	TestEqual(TEXT("One problem"), issues.size(), size_t{1});
	TestEqual(TEXT("Names the object"), issues.front().id, 1);
	TestFalse(TEXT("Refused"), field.CommitTerrain(0, session, &history));
	TestFalse(TEXT("Nothing recorded"), history.CanUndo());
	TestTrue(TEXT("Still pending"), session.IsDirty());
	field.RemoveObject(1);
	TestTrue(TEXT("Fine without it"), field.CommitTerrain(0, session, &history));
	return true;
}

SPATIAL_TEST(Structures, C89_SteepeningEditIsRefused)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	FEnvironmentObject statue = Thing(1, 2, 1);
	statue.maxSlope = 45.0f;
	TestTrue(TEXT("Allowed slope"), field.AddObject(statue));
	FTerrainEditSession session(*field.GetHeights());
	session.Raise({{3, 1}}, 4); // the far side of the slope goes up, so it gets steeper
	FTerrainHistory history;
	const std::vector<FTerrainIssue> issues = field.CheckTerrain(0, session.GetPreview());
	TestEqual(TEXT("One problem"), issues.size(), size_t{1});
	TestTrue(TEXT("Names the object"), !issues.empty() && issues.front().id == 1);
	TestFalse(TEXT("Refused"), field.CommitTerrain(0, session, &history));
	TestFalse(TEXT("Nothing recorded"), history.CanUndo());
	TestTrue(TEXT("Still pending"), session.IsDirty());
	field.RemoveObject(1);
	TestTrue(TEXT("Fine without it"), field.CommitTerrain(0, session, &history));
	return true;
}

SPATIAL_TEST(Structures, C89_UndoIsCheckedToo)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	FTerrainHistory history;
	FTerrainEditSession session(*field.GetHeights());
	session.Flatten({{2, 1}}, 0);
	TestTrue(TEXT("Flatten"), field.CommitTerrain(0, session, &history));
	FEnvironmentObject table = Thing(1, 2, 1);
	table.maxSlope = 0.0f;
	TestTrue(TEXT("Needs flat"), field.AddObject(table));
	TestFalse(TEXT("Undo would tilt it"), field.UndoTerrain(0, history));
	TestTrue(TEXT("Step kept"), history.CanUndo() && !history.CanRedo());
	field.RemoveObject(1);
	TestTrue(TEXT("Now it can"), field.UndoTerrain(0, history));
	return true;
}

SPATIAL_TEST(Structures, C69_SteepGroundRefusesAndUprightRestsHigh)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	FEnvironmentObject table = Thing(1, 2, 1);
	table.maxSlope = 10.0f;
	TestFalse(TEXT("Too steep"), field.AddObject(table));
	TestTrue(TEXT("Upright on the slope"), field.AddObject(Thing(2, 2, 1)));
	FObjectPose pose;
	field.GetObjectPose(2, pose);
	TestEqual(TEXT("On the high side"), pose.elevation, 1.0f);
	return true;
}

SPATIAL_TEST(Structures, C89_RedoIsCheckedToo)
{
	FBattlefield field = Field(6, 4);
	FTerrainHistory history;
	FTerrainEditSession session(*field.GetHeights());
	session.Raise({{3, 1}}, 2);
	TestTrue(TEXT("Commit"), field.CommitTerrain(0, session, &history));
	TestTrue(TEXT("Undo"), field.UndoTerrain(0, history));
	FEnvironmentObject table = Thing(1, 2, 1);
	table.maxSlope = 0.0f;
	TestTrue(TEXT("On flat ground"), field.AddObject(table));
	TestFalse(TEXT("Redo would tilt it"), field.RedoTerrain(0, history));
	TestTrue(TEXT("Step kept"), history.CanRedo() && !history.CanUndo());
	TestEqual(TEXT("Ground unchanged"), field.GetElevation({0, 3, 1}), 0.0f);
	return true;
}

SPATIAL_TEST(Structures, C70_C71_HillsAndAlignment)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	FEnvironmentObject rug = Thing(1, 2, 1);
	rug.alignToSurface = true;
	field.AddObject(rug);
	FObjectPose pose;
	field.GetObjectPose(1, pose);
	TestEqual(TEXT("Middle of the slope"), pose.elevation, 0.5f);
	TestTrue(TEXT("Leans back"), pose.normal.X < -0.7 && pose.normal.Z > 0.7);
	field.AddObject(Thing(2, 4, 1));
	field.GetObjectPose(2, pose);
	TestEqual(TEXT("On the hilltop"), pose.elevation, 1.0f);
	TestTrue(TEXT("Upright"), pose.normal.Z == 1.0);
	FEnvironmentObject bench = Thing(3, 2, 2);
	bench.footprint = {{0, 0}, {1, 0}};
	field.AddObject(bench);
	field.GetObjectPose(3, pose);
	TestEqual(TEXT("Rests on the high end"), pose.elevation, 1.0f);
	return true;
}

SPATIAL_TEST(Structures, C72_FindFlatAreas)
{
	FBattlefield field = Field(6, 2);
	Terrace(field);
	const std::vector<FSpot> flat = field.FindFlatAreas(0, 2, 2);
	TestEqual(TEXT("Below, above"), flat.size(), size_t{3});
	TestTrue(TEXT("First"), flat.front() == FSpot{0, 0, 0});
	TestEqual(TEXT("With tolerance"), field.FindFlatAreas(0, 2, 2, 1.0f).size(), size_t{5});
	field.RegisterUnit(Unit(1, 0, 0));
	TestEqual(TEXT("Occupied ground does not count"), field.FindFlatAreas(0, 2, 2).size(), size_t{2});
	TestTrue(TEXT("Too big"), field.FindFlatAreas(0, 9, 1).empty());
	TestTrue(TEXT("Bad layer"), field.FindFlatAreas(3, 1, 1).empty());
	return true;
}

SPATIAL_TEST(Structures, C73_C74_C75_WallsOnSlopes)
{
	FBattlefield field = Field(6, 4);
	Terrace(field);
	TestTrue(TEXT("Across the slope"), field.AddWall(Fence(1, EWallTop::Follow)));
	TestTrue(TEXT("Blocks"), field.GetEdge({0, 2, 1}, EDirection::South) == EEdgeKind::Wall);
	const std::vector<FWallPiece> follow = field.GetWallGeometry(1);
	TestEqual(TEXT("Five pieces"), follow.size(), size_t{5});
	TestEqual(TEXT("Low end"), follow[0].topFrom, 2.0f);
	TestEqual(TEXT("Rises"), follow[2].topTo, 3.0f);
	for (size_t i = 1; i < follow.size(); ++i)
	{
		TestEqual(TEXT("Tops meet"), follow[i - 1].topTo, follow[i].topFrom);
		TestEqual(TEXT("Feet meet"), follow[i - 1].baseTo, follow[i].baseFrom);
	}
	field.RemoveWall(1);
	field.AddWall(Fence(2, EWallTop::Level));
	for (const FWallPiece& piece : field.GetWallGeometry(2))
	{
		TestTrue(TEXT("One top"), piece.topFrom == 3.0f && piece.topTo == 3.0f);
	}
	field.RemoveWall(2);
	field.AddWall(Fence(3, EWallTop::Stepped));
	const std::vector<FWallPiece> stepped = field.GetWallGeometry(3);
	for (size_t i = 1; i < stepped.size(); ++i)
	{
		TestTrue(TEXT("Neighbours overlap"),
		         std::max(stepped[i - 1].baseFrom, stepped[i].baseFrom) <
		         std::min(stepped[i - 1].topFrom, stepped[i].topFrom));
	}
	return true;
}

SPATIAL_TEST(Structures, C75_WallRules)
{
	FBattlefield field = Field(6, 4);
	FWallRun gap = Fence(1, EWallTop::Follow);
	gap.segments.erase(gap.segments.begin() + 2);
	TestFalse(TEXT("Gap"), field.AddWall(gap));
	TestTrue(TEXT("Nothing left behind"), field.GetEdge({0, 0, 1}, EDirection::South) == EEdgeKind::Open);
	FUnitRecord tall = Unit(1, 0, 1);
	tall.footprint = {{0, 0}, {0, 1}};
	field.RegisterUnit(tall);
	TestFalse(TEXT("Unit across"), field.AddWall(Fence(1, EWallTop::Follow)));
	field.RemoveUnit(1);
	TestTrue(TEXT("Added"), field.AddWall(Fence(1, EWallTop::Follow)));
	TestFalse(TEXT("Used id"), field.AddWall(Fence(1, EWallTop::Follow)));
	TestFalse(TEXT("Taken sides"), field.AddWall(Fence(2, EWallTop::Follow)));
	TestFalse(TEXT("Cannot open a wall side"), field.SetEdge({0, 2, 1}, EDirection::South, EEdgeKind::Open));
	TestTrue(TEXT("A door in it"), field.SetEdge({0, 2, 1}, EDirection::South, EEdgeKind::DoorClosed));
	TestTrue(TEXT("Removed"), field.RemoveWall(1));
	TestTrue(TEXT("Door gone too"), field.GetEdge({0, 2, 1}, EDirection::South) == EEdgeKind::Open);
	TestFalse(TEXT("Twice"), field.RemoveWall(1));
	TestTrue(TEXT("No geometry"), field.GetWallGeometry(1).empty());
	return true;
}
