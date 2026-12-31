// Save, load and many actors (feature 39, tests 118-120).
#include "Tests/MovementTestsHelper.h"

namespace
{
// Two actors and a crate: the same definitions every time, as a game re-adds its scene.
struct FScene : FWorld
{
	FScene()
	{
		Add(1, 0, 0, 0.4);
		Add(2, 0, 3, 0.4);
		FObjectDef crate;
		crate.id = 10;
		crate.cell = FCell(1, 0);
		crate.pushable = true;
		moves.AddObject(crate);
	}

	FCell Object() const
	{
		FCell cell;
		moves.GetObjectCell(10, cell);
		return cell;
	}
};
}

MOVE_TEST(Snapshot, PositionFacingAndMotion) // 118
{
	FScene a;
	a.moves.Face(2, EDirection::Left);
	a.moves.Face(1, EDirection::Right);
	a.moves.Interact(1); // pushes the crate
	a.moves.Advance(0.1);
	const FMovementSnapshot saved = a.moves.Save();

	FScene b;
	TestTrue(TEXT("load"), b.moves.Load(saved));
	TestTrue(TEXT("positions"), b.At(1, 1, 0) && b.At(2, 0, 3) && b.Object() == FCell(2, 0));
	TestTrue(TEXT("old cell free"), !b.grid.IsBlocked(0, 0) && b.grid.IsBlocked(2, 0));
	TestEqual(TEXT("facing"), b.Facing(2), EDirection::Left);
	TestEqual(TEXT("facing of the walker"), b.Facing(1), EDirection::Right);
	TestTrue(TEXT("still walking"), b.moves.IsMoving(1));
	double x = 0, y = 0;
	b.moves.GetVisualPosition(1, x, y);
	TestTrue(TEXT("where it was"), x == 0.25 && y == 0.0);
	b.moves.Advance(0.3);
	TestFalse(TEXT("finishes on time"), b.moves.IsMoving(1));
	TestEqual(TEXT("no events from the load itself"), b.Count(EMovementEvent::MoveStarted), 0);
	return true;
}

MOVE_TEST(Snapshot, ScriptsLocksAndPause) // 118, 119
{
	FScene a;
	a.moves.RunScript(2, {EDirection::Right, EDirection::Right});
	a.moves.Lock(1, ELockReason::Dialog);
	a.moves.SetSpeedScale(1, 2.0);
	a.moves.SetPaused(true);
	a.moves.LockAll(ELockReason::Cutscene);
	const FMovementSnapshot saved = a.moves.Save();

	FScene b;
	TestTrue(TEXT("load"), b.moves.Load(saved));
	TestTrue(TEXT("state"), b.moves.IsPaused() && b.moves.IsLocked(1) && b.moves.IsScripted(2));
	const FMovementSnapshot again = b.moves.Save();
	TestTrue(TEXT("speed"), !again.actors.empty() && again.actors.front().speed == 2.0);
	b.moves.SetPaused(false);
	b.moves.Advance(2.0);
	TestTrue(TEXT("script goes on"), b.At(2, 2, 3));
	b.moves.Unlock(1, ELockReason::Dialog);
	TestTrue(TEXT("the lock on everyone came back"), b.moves.UnlockAll(ELockReason::Cutscene));
	b.moves.Face(1, EDirection::Down);
	TestEqual(TEXT("free again"), b.moves.RequestMove(1, EDirection::Down), EMoveResult::Started);
	return true;
}

MOVE_TEST(Snapshot, SceneChangeInOneSystem) // 119
{
	FScene w;
	const FMovementSnapshot start = w.moves.Save();
	w.moves.Teleport(1, FCell(4, 4));
	w.moves.Teleport(2, FCell(0, 0));
	TestTrue(TEXT("back"), w.moves.Load(start)); // actor 2 sits where actor 1 goes: both are listed
	TestTrue(TEXT("positions"), w.At(1, 0, 0) && w.At(2, 0, 3));
	TestFalse(TEXT("nothing left behind"), w.grid.IsBlocked(4, 4));
	TestTrue(TEXT("twice"), w.moves.Load(w.moves.Save()));
	TestTrue(TEXT("still there"), w.At(1, 0, 0) && w.At(2, 0, 3) && w.Object() == FCell(1, 0));
	return true;
}

MOVE_TEST(Snapshot, BadSnapshotChangesNothing) // 119
{
	FScene w;
	FMovementSnapshot saved = w.moves.Save();
	w.moves.Teleport(1, FCell(4, 4));

	FMovementSnapshot unknown = saved;
	unknown.actors.front().id = 77;
	TestFalse(TEXT("unknown id"), w.moves.Load(unknown));
	FMovementSnapshot clash = saved;
	clash.actors[1].cell = clash.actors[0].cell;
	TestFalse(TEXT("two on a cell"), w.moves.Load(clash));
	FMovementSnapshot diagonal = saved;
	diagonal.actors.front().script = {EDirection::UpRight};
	TestFalse(TEXT("a step the actor cannot take"), w.moves.Load(diagonal));
	FMovementSnapshot future = saved;
	future.version = kSnapshotVersion + 1;
	TestFalse(TEXT("other version"), w.moves.Load(future));
	w.grid.SetTileWeight(0, 0, FGrid::kImpassableWeight);
	TestFalse(TEXT("wall now"), w.moves.Load(saved));
	w.grid.SetTileWeight(0, 0, 1);
	w.Add(3, 0, 0);
	TestFalse(TEXT("taken by a stranger"), w.moves.Load(saved));
	TestTrue(TEXT("untouched"), w.At(1, 4, 4) && w.At(2, 0, 3) && w.At(3, 0, 0));
	return true;
}

MOVE_TEST(Snapshot, ManyActorsAreIndependent) // 120
{
	FWorld w;
	for (int32 i = 0; i < 5; ++i)
	{
		w.Add(i + 1, 0, i, 0.1 * (i + 1));
		w.moves.RequestMove(i + 1, EDirection::Right);
	}
	w.moves.Lock(3, ELockReason::Disabled);
	w.moves.Advance(0.25);
	TestTrue(TEXT("fast ones done"), !w.moves.IsMoving(1) && !w.moves.IsMoving(2) && w.moves.IsMoving(3));
	w.moves.RemoveActor(4);
	TestTrue(TEXT("a save and load keeps them apart"), w.moves.Load(w.moves.Save()) && w.moves.IsMoving(3) &&
		w.moves.IsLocked(3) && !w.moves.IsLocked(5));
	w.moves.Advance(1.0); // a lock does not stop the step already started
	TestTrue(TEXT("each arrived"), w.At(1, 1, 0) && w.At(2, 1, 1) && w.At(3, 1, 2) && w.At(5, 1, 4));
	return true;
}
