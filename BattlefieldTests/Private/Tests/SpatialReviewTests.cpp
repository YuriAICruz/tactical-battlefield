// Cases found by the whole-branch review.
#include "Tests/SpatialTestsHelper.h"
#include "Spatial/BattlefieldCodec.h"
#include <algorithm>

SPATIAL_TEST(Review, MovingAFoundationLeavesNoStepBehind)
{
	FBattlefield field = Field(8, 8);
	const std::vector<int16> flat = field.GetHeights()->GetCorners();
	FFoundation slab;
	slab.id = 1;
	slab.cells = {{3, 3}};
	slab.elevation = 4.0f;
	slab.terrain = EFoundationTerrain::LevelAndBlend;
	TestTrue(TEXT("Added"), field.AddFoundation(slab));
	TestTrue(TEXT("Lowered"), field.SetFoundationElevation(1, 0.0f));
	TestTrue(TEXT("Ring is flat again"), field.GetHeights()->GetCorners() == flat);
	field.SetFoundationElevation(1, 3.0f);
	TestTrue(TEXT("Removed"), field.RemoveFoundation(1));
	TestTrue(TEXT("As before"), field.GetHeights()->GetCorners() == flat);
	return true;
}

SPATIAL_TEST(Review, RemovingOneOfTwoNeighboursKeepsTheOther)
{
	FBattlefield field = Field(8, 8);
	const std::vector<int16> flat = field.GetHeights()->GetCorners();
	FFoundation left;
	left.id = 1;
	left.cells = {{2, 2}};
	left.elevation = 2.0f;
	FFoundation right = left;
	right.id = 2;
	right.cells = {{3, 2}};
	field.AddFoundation(left);
	TestTrue(TEXT("Neighbour"), field.AddFoundation(right));
	TestTrue(TEXT("Remove the first"), field.RemoveFoundation(1));
	TestEqual(TEXT("The other still level"), field.GetElevation({0, 3, 2}), 2.0f);
	TestTrue(TEXT("Remove the second"), field.RemoveFoundation(2));
	TestTrue(TEXT("All back"), field.GetHeights()->GetCorners() == flat);
	return true;
}

SPATIAL_TEST(Review, DemolishingABuilding)
{
	FBattlefield field = Field(8, 8);
	const std::vector<int16> flat = field.GetHeights()->GetCorners();
	field.AddBuilding({1, {{2, 2}, {3, 2}}, 3});
	const int32 first = field.GetBuildingLayer(1, 1);
	field.SetEdge({first, 2, 2}, EDirection::North, EEdgeKind::Wall);
	TestTrue(TEXT("Stairs"), field.AddRamp({1, ERampKind::Stairs, {0, 0, 2}, {first, 2, 2}, 70.0f}));
	field.RegisterUnit(Unit(1, 2, 2, ETeams::Player, first));
	TestFalse(TEXT("Someone is upstairs"), field.RemoveBuilding(1));
	field.RemoveUnit(1);
	TestTrue(TEXT("Demolished"), field.RemoveBuilding(1));
	TestFalse(TEXT("Gone"), field.RemoveBuilding(1));
	TestEqual(TEXT("No floor upstairs"), field.HasSurface({first, 2, 2}), false);
	TestEqual(TEXT("No stairs"), field.GetLinks().size(), size_t{0});
	TestTrue(TEXT("No wall"), field.GetEdge({first, 2, 2}, EDirection::North) == EEdgeKind::Open);
	TestTrue(TEXT("Ground back"), field.GetHeights()->GetCorners() == flat);
	FBattlefield loaded;
	TestTrue(TEXT("Saves"), FBattlefieldCodec::Load(FBattlefieldCodec::Save(field), loaded));
	const int32 layers = loaded.GetLayerCount();
	TestTrue(TEXT("Build again"), loaded.AddBuilding({2, {{5, 5}}, 3}));
	TestEqual(TEXT("Empty layers reused"), loaded.GetLayerCount(), layers);
	return true;
}

SPATIAL_TEST(Review, AcceptedMoveIntoARefusedUnitsCellIsReported)
{
	FBattlefield field = Field(3, 3);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 1, 0));
	field.RegisterUnit(Unit(3, 0, 1));
	// Unit 2 takes unit 1's cell first; then unit 1 cannot move, so unit 2 cannot either.
	const std::vector<FMoveConflict> conflicts = field.CheckMoves({{2, {0, 0, 0}}, {1, {0, 0, 1}}});
	TestEqual(TEXT("Both reported"), conflicts.size(), size_t{2});
	TestTrue(TEXT("Unit 2 too"),
	         std::ranges::any_of(conflicts, [](const FMoveConflict& c) { return c.unitId == 2; }));
	return true;
}

SPATIAL_TEST(Review, DeploymentRefusesABodySplitByAWall)
{
	FBattlefield field = Field(3, 3);
	field.SetEdge({0, 0, 0}, EDirection::East, EEdgeKind::Wall);
	FUnitRecord wide = Unit(1, 0, 0);
	wide.footprint = {{0, 0}, {1, 0}};
	TestTrue(TEXT("Same answer as registering"), field.CheckDeployment(wide) == EDeployResult::Impassable);
	TestFalse(TEXT("Refused"), field.RegisterUnit(wide));
	return true;
}

SPATIAL_TEST(Review, ALinkCannotReplaceARampsLink)
{
	FBattlefield field = Field(8, 3);
	FHeightMap heights = *field.GetHeights();
	heights.SetCellSteps(6, 0, 1);
	field.SetHeights(0, heights);
	TestTrue(TEXT("Ramp"), field.AddRamp({1, ERampKind::Ramp, {0, 0, 0}, {0, 6, 0}}));
	TestFalse(TEXT("Same way"), field.AddLink({{0, 0, 0}, {0, 6, 0}, 9.0f, true}));
	TestFalse(TEXT("Other way"), field.AddLink({{0, 6, 0}, {0, 0, 0}, 9.0f, true}));
	field.RemoveRamp(1);
	TestTrue(TEXT("Free again"), field.AddLink({{0, 0, 0}, {0, 6, 0}, 9.0f, true}));
	return true;
}
