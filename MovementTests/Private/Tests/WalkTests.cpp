// Basic steps and use of the grid (feature 39, tests 1-18).
#include "Tests/MovementTestsHelper.h"

namespace
{
bool StepsTo(EDirection direction, int32 x, int32 y)
{
	FWorld w;
	w.Add(1, 2, 2);
	return w.moves.RequestMove(1, direction) == EMoveResult::Started && w.At(1, x, y) &&
		w.grid.TryGetTile(2, 2)->unit == nullptr;
}
}

MOVE_TEST(Walk, OneCellUp) // 1
{
	TestTrue(TEXT("up"), StepsTo(EDirection::Up, 2, 1));
	return true;
}

MOVE_TEST(Walk, OneCellDown) // 2
{
	TestTrue(TEXT("down"), StepsTo(EDirection::Down, 2, 3));
	return true;
}

MOVE_TEST(Walk, OneCellLeft) // 3
{
	TestTrue(TEXT("left"), StepsTo(EDirection::Left, 1, 2));
	return true;
}

MOVE_TEST(Walk, OneCellRight) // 4
{
	TestTrue(TEXT("right"), StepsTo(EDirection::Right, 3, 2));
	return true;
}

MOVE_TEST(Walk, ConsecutiveSteps) // 5, 6
{
	FWorld w;
	w.Add(1, 0, 0);
	for (const EDirection d : {EDirection::Right, EDirection::Right, EDirection::Down})
	{
		TestEqual(TEXT("step"), w.moves.RequestMove(1, d), EMoveResult::Started);
	}
	TestTrue(TEXT("grid position follows"), w.At(1, 2, 1));
	TestTrue(TEXT("grid has one position"), w.grid.TryGetTile(1, 0)->unit == nullptr);
	return true;
}

MOVE_TEST(Walk, VisualPositionEndsOnGridCell) // 7
{
	FWorld w;
	w.Add(1, 1, 1, 0.2);
	w.moves.RequestMove(1, EDirection::Right);
	double x = 0, y = 0;
	w.moves.Advance(0.1);
	w.moves.GetVisualPosition(1, x, y);
	TestTrue(TEXT("halfway"), x == 1.5 && y == 1.0);
	w.moves.Advance(0.5);
	w.moves.GetVisualPosition(1, x, y);
	TestTrue(TEXT("exactly there"), x == 2.0 && y == 1.0 && w.At(1, 2, 1));
	return true;
}

MOVE_TEST(Walk, NoDiagonalSteps) // 8
{
	FWorld w;
	w.Add(1, 2, 2, 0.0, true);
	for (const EDirection d : {EDirection::UpRight, EDirection::DownRight, EDirection::DownLeft, EDirection::UpLeft})
	{
		TestEqual(TEXT("refused"), w.moves.RequestMove(1, d), EMoveResult::Unsupported);
	}
	TestTrue(TEXT("still there"), w.At(1, 2, 2));
	return true;
}

MOVE_TEST(Walk, TwoInputsNeverMakeADiagonal) // 9
{
	FWorld w;
	w.Add(1, 2, 2, 0.2);
	TestEqual(TEXT("first"), w.moves.RequestMove(1, EDirection::Up), EMoveResult::Started);
	TestEqual(TEXT("second waits"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Busy);
	w.moves.Advance(1.0);
	TestTrue(TEXT("one straight step"), w.At(1, 2, 1));
	return true;
}

MOVE_TEST(Walk, FailedStepStaysPut) // 10, 11
{
	FWorld w;
	w.Add(1, 2, 2);
	w.grid.SetTileWeight(3, 2, FGrid::kImpassableWeight);
	TestEqual(TEXT("wall"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestTrue(TEXT("same cell"), w.At(1, 2, 2));
	TestFalse(TEXT("not moving"), w.moves.IsMoving(1));
	return true;
}

MOVE_TEST(Walk, WalkableCellAllowed) // 12
{
	FWorld w;
	w.Add(1, 2, 2);
	w.grid.SetTileWeight(3, 2, 2); // heavy terrain is still walkable
	TestEqual(TEXT("enter"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	return true;
}

MOVE_TEST(Walk, NotOutsideTheGrid) // 13
{
	FWorld w;
	w.Add(1, 0, 0);
	TestEqual(TEXT("left edge"), w.moves.RequestMove(1, EDirection::Left), EMoveResult::OutOfBounds);
	TestEqual(TEXT("top edge"), w.moves.RequestMove(1, EDirection::Up), EMoveResult::OutOfBounds);
	TestTrue(TEXT("same cell"), w.At(1, 0, 0));
	return true;
}

MOVE_TEST(Walk, NotIntoAnImmovableObject) // 14
{
	FWorld w;
	w.Add(1, 2, 2);
	FGridEntity statue(99); // anything the client puts on the grid blocks
	w.grid.MoveUnitToTile({3, 2}, &statue);
	TestEqual(TEXT("statue"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	w.grid.RemoveUnitFromTile(&statue);
	return true;
}

MOVE_TEST(Walk, NotIntoAnotherActor) // 15
{
	FWorld w;
	w.Add(1, 2, 2);
	w.Add(2, 3, 2);
	TestEqual(TEXT("occupied"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestTrue(TEXT("both unmoved"), w.At(1, 2, 2) && w.At(2, 3, 2));
	TestFalse(TEXT("cannot spawn on an actor"), w.Add(3, 3, 2));
	return true;
}

MOVE_TEST(Walk, ThroughNonBlockingCells) // 16
{
	FWorld w;
	w.Add(1, 0, 0);
	w.grid.SetTileTag(1, 0, 7); // a marked but walkable cell
	w.moves.RequestMove(1, EDirection::Right);
	TestEqual(TEXT("and out again"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	TestEqual(TEXT("tag kept"), w.grid.GetTileTag(1, 0), 7);
	return true;
}

MOVE_TEST(Walk, CellIsClaimedWhenTheStepStarts) // 6, 18
{
	FWorld w;
	w.Add(1, 1, 1, 0.2);
	w.Add(2, 3, 1, 0.2);
	w.moves.RequestMove(1, EDirection::Right);
	TestEqual(TEXT("taken mid-step"), w.moves.RequestMove(2, EDirection::Left), EMoveResult::Blocked);
	TestTrue(TEXT("origin already free"), w.Add(3, 1, 1));
	return true;
}

MOVE_TEST(Walk, BadActorsAndValues)
{
	FWorld w;
	w.Add(1, 1, 1);
	TestFalse(TEXT("id 0"), w.Add(0, 0, 0));
	TestFalse(TEXT("used id"), w.Add(1, 0, 0));
	TestFalse(TEXT("outside"), w.Add(2, 9, 9));
	TestEqual(TEXT("unknown move"), w.moves.RequestMove(7, EDirection::Up), EMoveResult::UnknownActor);
	TestFalse(TEXT("unknown turn"), w.moves.Face(7, EDirection::Up));
	w.Add(4, 3, 3, 1.0e300);
	w.moves.RequestMove(4, EDirection::Up);
	w.moves.Advance(1.0e300);
	TestFalse(TEXT("huge times are capped"), w.moves.IsMoving(4));
	w.grid.ClearUnits();
	TestEqual(TEXT("unit taken off the grid"), w.moves.RequestMove(1, EDirection::Up), EMoveResult::Detached);
	return true;
}

MOVE_TEST(Walk, DestructorFreesCells)
{
	FGrid grid(3, 3);
	{
		FMovementSystem moves(grid);
		FActorDef def;
		def.id = 1;
		moves.AddActor(def);
		TestTrue(TEXT("placed"), grid.IsBlocked(0, 0));
	}
	TestFalse(TEXT("freed"), grid.IsBlocked(0, 0));
	return true;
}

MOVE_TEST(Walk, ReadsTheGridLive) // 17, 18
{
	FWorld w;
	w.Add(1, 2, 2);
	w.grid.SetTileWeight(3, 2, FGrid::kImpassableWeight);
	TestEqual(TEXT("closed"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	w.grid.SetTileWeight(3, 2, 0);
	TestEqual(TEXT("opened"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	TestTrue(TEXT("the grid records the actor"), w.grid.TryGetTile(3, 2)->unit != nullptr);
	TestEqual(TEXT("unit id"), w.grid.TryGetTile(3, 2)->unit->GetUnitId(), 1u);
	return true;
}
