// Phase 5 of docs/features/37: edge walls, doors, windows and cover.
#include "Tests/SpatialTestsHelper.h"

namespace
{
	FTerrainType CoverTerrain(int32 id, ECover cover)
	{
		FTerrainType type = Terrain(id);
		type.cover = cover;
		return type;
	}
}

SPATIAL_TEST(Cover, B49_EdgesAreSharedAndRemovable)
{
	FBattlefield field = Field(4, 4);
	TestTrue(TEXT("Set"), field.SetEdge({0, 1, 1}, EDirection::East, EEdgeKind::Wall));
	TestTrue(TEXT("Seen from the neighbour"), field.GetEdge({0, 2, 1}, EDirection::West) == EEdgeKind::Wall);
	field.SetEdge({0, 0, 0}, EDirection::North, EEdgeKind::Wall);
	TestTrue(TEXT("Border edge"), field.GetEdge({0, 0, 0}, EDirection::North) == EEdgeKind::Wall);
	TestTrue(TEXT("Not mixed up with another side"), field.GetEdge({0, 0, 0}, EDirection::West) == EEdgeKind::Open);
	field.SetEdge({0, 2, 1}, EDirection::West, EEdgeKind::Open);
	TestTrue(TEXT("Removed"), field.GetEdge({0, 1, 1}, EDirection::East) == EEdgeKind::Open);
	TestFalse(TEXT("Outside"), field.SetEdge({0, 9, 9}, EDirection::East, EEdgeKind::Wall));
	return true;
}

SPATIAL_TEST(Cover, B49_EdgesBlockMovement)
{
	FBattlefield field = Field(3, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::DoorClosed);
	TestFalse(TEXT("Closed door"), field.CanStep(1, {0, 1, 0}, FMoveRules{}));
	TestTrue(TEXT("Opens"), field.SetDoorOpen({0, 0, 0}, EDirection::East, true));
	TestTrue(TEXT("Open door"), field.CanStep(1, {0, 1, 0}, FMoveRules{}));
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::Window);
	TestFalse(TEXT("Window"), field.CanStep(1, {0, 1, 0}, FMoveRules{}));
	TestFalse(TEXT("A window is no door"), field.SetDoorOpen({0, 0, 0}, EDirection::East, true));
	return true;
}

SPATIAL_TEST(Cover, B49_NoCornerCuttingOrStraddling)
{
	FBattlefield field = Field(3, 3);
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::Wall);
	field.RegisterUnit(Unit(1, 0, 0));
	FMoveRules rules;
	rules.adjacency = EAdjacency::Eight;
	TestFalse(TEXT("Past the end of a wall"), field.CanStep(1, {0, 1, 1}, rules));
	FUnitRecord wide = Unit(2, 0, 0);
	wide.footprint = {{0, 0}, {1, 0}};
	field.RemoveUnit(1);
	TestFalse(TEXT("Across the wall"), field.RegisterUnit(wide));
	return true;
}

SPATIAL_TEST(Cover, B46_EdgesBlockSight)
{
	FBattlefield field = Field(3, 3);
	TestTrue(TEXT("Open"), field.HasLineOfSight({0, 0, 0}, {0, 2, 0}));
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::Wall);
	TestFalse(TEXT("Wall"), field.HasLineOfSight({0, 0, 0}, {0, 2, 0}));
	TestFalse(TEXT("Both directions"), field.HasLineOfSight({0, 2, 0}, {0, 0, 0}));
	TestTrue(TEXT("Past one corner side"), field.HasLineOfSight({0, 0, 0}, {0, 2, 2}));
	field.SetEdge({0, 0, 0}, EDirection::South, EEdgeKind::Wall);
	TestFalse(TEXT("Both ways round the corner shut"), field.HasLineOfSight({0, 0, 0}, {0, 2, 2}));
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::Window);
	TestTrue(TEXT("Through the window"), field.HasLineOfSight({0, 0, 0}, {0, 2, 0}));
	return true;
}

SPATIAL_TEST(Cover, B43_CellAndObjectCover)
{
	FBattlefield field = Field(5, 5);
	field.DefineTerrain(CoverTerrain(1, ECover::Half));
	field.SetTerrain({0, 1, 1}, 1);
	TestTrue(TEXT("Terrain"), field.GetCellCover({0, 1, 1}) == ECover::Half);
	FEnvironmentObject crate;
	crate.id = 1;
	crate.origin = {0, 1, 1};
	crate.cover = ECover::Full;
	field.AddObject(crate);
	TestTrue(TEXT("The better one"), field.GetCellCover({0, 1, 1}) == ECover::Full);
	field.RemoveObject(1);
	TestTrue(TEXT("Back"), field.GetCellCover({0, 1, 1}) == ECover::Half);
	TestTrue(TEXT("Outside"), field.GetCellCover({0, 9, 9}) == ECover::None);
	return true;
}

SPATIAL_TEST(Cover, B44_CoverOnlyOnTheFacingSide)
{
	FBattlefield field = Field(5, 5);
	field.SetEdge({0, 2, 2}, EDirection::East, EEdgeKind::Wall);
	TestTrue(TEXT("From the east"), field.GetCover({0, 2, 2}, {0, 4, 2}) == ECover::Full);
	TestTrue(TEXT("From behind"), field.GetCover({0, 2, 2}, {0, 0, 2}) == ECover::None);
	TestTrue(TEXT("Flanked on the diagonal"), field.GetCover({0, 2, 2}, {0, 4, 4}) == ECover::None);
	field.SetEdge({0, 2, 2}, EDirection::South, EEdgeKind::Low);
	TestTrue(TEXT("Lower of both sides"), field.GetCover({0, 2, 2}, {0, 4, 4}) == ECover::Half);
	TestTrue(TEXT("Same cell"), field.GetCover({0, 2, 2}, {0, 2, 2}) == ECover::None);
	return true;
}

SPATIAL_TEST(Cover, B44_FacingSidesFollowRotation)
{
	FBattlefield field = Field(5, 5);
	field.SetEdge({0, 2, 2}, EDirection::East, EEdgeKind::Wall);
	field.RegisterUnit(Unit(1, 2, 2));
	ECover sides[4];
	TestTrue(TEXT("Known unit"), field.GetUnitFacingCover(1, sides));
	TestTrue(TEXT("In front"), sides[0] == ECover::Full);
	field.RotateUnit(1, 1);
	field.GetUnitFacingCover(1, sides);
	TestTrue(TEXT("Now on the left"), sides[3] == ECover::Full && sides[0] == ECover::None);
	TestTrue(TEXT("Against an attacker"), field.GetUnitCover(1, {0, 4, 2}) == ECover::Full);
	TestFalse(TEXT("Unknown unit"), field.GetUnitFacingCover(9, sides));
	return true;
}

SPATIAL_TEST(Cover, G25_HeightChangesCover)
{
	FBattlefield field = Field(7, 1);
	field.SetEdge({0, 1, 0}, EDirection::East, EEdgeKind::Low);
	TestTrue(TEXT("Level attacker"), field.GetCover({0, 1, 0}, {0, 6, 0}) == ECover::Half);
	FHeightMap heights = *field.GetHeights();
	heights.SetCellSteps(6, 0, 3);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Shot from above"), field.GetCover({0, 1, 0}, {0, 6, 0}) == ECover::None);
	heights.SetCellSteps(6, 0, 0);
	heights.SetCellSteps(3, 0, 4);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Rising ground is full cover"), field.GetCover({0, 1, 0}, {0, 6, 0}) == ECover::Full);
	return true;
}

SPATIAL_TEST(Cover, B44_AdjacentAttackerAndOwnCell)
{
	FBattlefield field = Field(5, 5);
	field.DefineTerrain(CoverTerrain(1, ECover::Half));
	field.SetTerrain({0, 3, 2}, 1);
	TestTrue(TEXT("Attacker's own bush does not cover the target"),
	         field.GetCover({0, 2, 2}, {0, 3, 2}) == ECover::None);
	TestTrue(TEXT("It does from further away"), field.GetCover({0, 2, 2}, {0, 4, 2}) == ECover::Half);
	field.SetTerrain({0, 2, 2}, 1);
	TestTrue(TEXT("Standing in cover counts from behind"), field.GetCover({0, 2, 2}, {0, 0, 2}) == ECover::Half);
	return true;
}

SPATIAL_TEST(Cover, B44_MainSideAndSightBlockingObjects)
{
	FBattlefield field = Field(5, 5);
	field.SetEdge({0, 2, 2}, EDirection::East, EEdgeKind::Wall);
	TestTrue(TEXT("Mostly from the east"), field.GetCover({0, 2, 2}, {0, 4, 3}) == ECover::Full);
	FEnvironmentObject screen;
	screen.id = 1;
	screen.origin = {0, 1, 2};
	screen.blocksSight = true;
	TestTrue(TEXT("Added"), field.AddObject(screen));
	TestTrue(TEXT("Hides like a wall"), field.GetCover({0, 2, 2}, {0, 0, 2}) == ECover::Full);
	return true;
}

SPATIAL_TEST(Cover, G25_NeighbourGroundIsCover)
{
	FBattlefield field = Field(7, 1);
	FHeightMap heights = *field.GetHeights();
	heights.SetCellSteps(3, 0, 2);
	field.SetHeights(0, heights);
	TestTrue(TEXT("One up next door is half"), field.GetCover({0, 1, 0}, {0, 6, 0}) == ECover::Half);
	heights.SetCellSteps(3, 0, 4);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Two up is full"), field.GetCover({0, 1, 0}, {0, 6, 0}) == ECover::Full);
	return true;
}

SPATIAL_TEST(Cover, B43_ConfigLoadsEdges)
{
	FBattlefieldConfig config;
	config.width = 2;
	config.height = 1;
	config.edges = {{{0, 0, 0}, EDirection::East, EEdgeKind::Wall}};
	FBattlefield field;
	TestTrue(TEXT("Loads"), FBattlefield::Load(config, field));
	TestTrue(TEXT("Wall"), field.GetEdge({0, 1, 0}, EDirection::West) == EEdgeKind::Wall);
	config.edges[0].spot.x = 5;
	TestFalse(TEXT("Outside refused"), FBattlefield::Load(config, field));
	return true;
}
