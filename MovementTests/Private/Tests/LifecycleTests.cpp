// Concurrency, removal, grid changes and teleport (feature 39, tests 19, 20, 111-113, 115-117). The steps are not
// thread safe: "simultaneous" means requests in the same frame.
#include "Tests/MovementTestsHelper.h"

MOVE_TEST(Lifecycle, OneOwnerPerCell) // 19, 111
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.Add(2, 2, 0, 0.3);
	TestEqual(TEXT("first wins"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	TestEqual(TEXT("second refused"), w.moves.RequestMove(2, EDirection::Left), EMoveResult::Blocked);
	w.moves.Advance(1.0);
	TestTrue(TEXT("both intact"), w.At(1, 1, 0) && w.At(2, 2, 0));
	TestEqual(TEXT("no swap one way"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestEqual(TEXT("no swap the other"), w.moves.RequestMove(2, EDirection::Left), EMoveResult::Blocked);

	FWorld reversed; // the first request wins, not the lower id
	reversed.Add(1, 0, 0, 0.3);
	reversed.Add(2, 2, 0, 0.3);
	TestEqual(TEXT("id 2 first"), reversed.moves.RequestMove(2, EDirection::Left), EMoveResult::Started);
	TestEqual(TEXT("id 1 refused"), reversed.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	return true;
}

MOVE_TEST(Lifecycle, BlockedBeforeCommit) // 20
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	FGridEntity crate(50);
	TestFalse(TEXT("free when the player decided"), w.grid.IsBlocked(1, 0));
	w.grid.MoveUnitToTile({1, 0}, &crate);
	TestEqual(TEXT("rejected"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestTrue(TEXT("unmoved"), w.At(1, 0, 0));
	TestTrue(TEXT("the crate keeps its cell"), w.grid.TryGetTile(1, 0)->unit == &crate);
	TestEqual(TEXT("no step started"), w.Count(EMovementEvent::MoveStarted), 0);
	w.grid.ForgetUnit(&crate);
	return true;
}

MOVE_TEST(Lifecycle, DuplicateRequests) // 112
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.2);
	TestEqual(TEXT("duplicate"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Busy);
	w.moves.Advance(0.1); // the step was not restarted
	TestFalse(TEXT("arrived on time"), w.moves.IsMoving(1));
	TestEqual(TEXT("one start"), w.Count(EMovementEvent::MoveStarted), 1);
	TestTrue(TEXT("one cell"), w.At(1, 1, 0));
	return true;
}

MOVE_TEST(Lifecycle, RemovedWhileMoving) // 113
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.moves.RequestMove(1, EDirection::Right);
	TestTrue(TEXT("removed"), w.moves.RemoveActor(1));
	TestEqual(TEXT("cancelled"), w.Count(EMovementEvent::MoveCancelled), 1);
	TestFalse(TEXT("cells free"), w.grid.IsBlocked(0, 0) || w.grid.IsBlocked(1, 0));
	w.moves.Advance(1.0);
	TestEqual(TEXT("never finishes"), w.Count(EMovementEvent::MoveFinished), 0);
	TestFalse(TEXT("gone"), w.moves.RemoveActor(1));
	TestTrue(TEXT("id usable again"), w.Add(1, 1, 0));
	return true;
}

MOVE_TEST(Lifecycle, RemovedByAListener) // 113
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.Add(2, 0, 1, 0.6); // still walking when actor 1 arrives
	w.moves.Subscribe([&](const FMovementEvent& e)
	{
		if (e.type == EMovementEvent::MoveFinished && e.actor == 1)
		{
			w.moves.RemoveActor(2);
		}
	});
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.RequestMove(2, EDirection::Right);
	w.moves.Advance(1.0);
	TestFalse(TEXT("second gone"), w.grid.IsBlocked(1, 1));
	TestTrue(TEXT("cancelled mid-step"), w.Heard(EMovementEvent::MoveCancelled, 2, {0, 1}, {1, 1}));
	TestEqual(TEXT("only actor 1 finished"), w.Count(EMovementEvent::MoveFinished), 1);
	return true;
}

MOVE_TEST(Lifecycle, GridChangesWhileMoving) // 115
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.moves.RequestMove(1, EDirection::Right);
	w.grid.SetTileWeight(1, 0, FGrid::kImpassableWeight);
	w.moves.Advance(1.0);
	TestTrue(TEXT("the committed step finishes"), w.At(1, 1, 0));
	TestEqual(TEXT("can still leave"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	return true;
}

MOVE_TEST(Lifecycle, Teleport) // 116, 117
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	w.Add(2, 4, 4);
	w.moves.RequestMove(1, EDirection::Right);
	TestFalse(TEXT("not onto an actor"), w.moves.Teleport(1, {4, 4}));
	TestFalse(TEXT("not outside"), w.moves.Teleport(1, {9, 0}));
	TestTrue(TEXT("a refusal keeps the step"), w.moves.IsMoving(1));
	TestTrue(TEXT("teleport"), w.moves.Teleport(1, {3, 3}));
	TestFalse(TEXT("step cancelled"), w.moves.IsMoving(1));
	TestEqual(TEXT("cancel event"), w.Count(EMovementEvent::MoveCancelled), 1);
	TestEqual(TEXT("teleport event"), w.Count(EMovementEvent::Teleported), 1);
	TestEqual(TEXT("no walking start"), w.Count(EMovementEvent::MoveStarted), 1);
	TestTrue(TEXT("new cell"), w.At(1, 3, 3) && !w.grid.IsBlocked(1, 0));
	return true;
}
