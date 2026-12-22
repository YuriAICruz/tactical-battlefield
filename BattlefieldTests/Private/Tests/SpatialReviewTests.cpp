// Cases found by the whole-branch review.
#include "Tests/SpatialTestsHelper.h"
#include <algorithm>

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
