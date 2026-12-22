// Timing, speed and pause (feature 39, tests 31-40). Instant steps (32) and exact arrival (37) are also in
// WalkTests.
#include "Tests/MovementTestsHelper.h"

namespace
{
double X(const FWorld& w, FThingId id)
{
	double x = 0, y = 0;
	w.moves.GetVisualPosition(id, x, y);
	return x;
}
}

MOVE_TEST(Timing, ConfigurableDuration) // 31, 33, 37
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.1);
	TestTrue(TEXT("a quarter"), X(w, 1) == 0.25);
	w.moves.Advance(0.299);
	TestTrue(TEXT("still walking"), w.moves.IsMoving(1));
	w.moves.Advance(0.001);
	TestTrue(TEXT("done"), !w.moves.IsMoving(1) && X(w, 1) == 1.0);
	return true;
}

MOVE_TEST(Timing, InstantSteps) // 32
{
	FWorld w;
	w.Add(1, 0, 0, 0.0);
	w.moves.RequestMove(1, EDirection::Right);
	TestTrue(TEXT("already there"), !w.moves.IsMoving(1) && X(w, 1) == 1.0);
	return true;
}

MOVE_TEST(Timing, NoInterruptionByDefault) // 34
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.2);
	TestEqual(TEXT("busy"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Busy);
	TestTrue(TEXT("step goes on"), X(w, 1) == 0.5);
	return true;
}

MOVE_TEST(Timing, InterruptionWhenEnabled) // 34
{
	FWorld w;
	FActorDef def;
	def.id = 1;
	def.walkDuration = 0.4;
	def.interruptible = true;
	w.moves.AddActor(def);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.2);
	TestEqual(TEXT("accepted"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Started);
	TestTrue(TEXT("the old step arrives"), w.Heard(EMovementEvent::MoveFinished, 1, {0, 0}, {1, 0}));
	TestTrue(TEXT("new step"), w.Heard(EMovementEvent::MoveStarted, 1, {1, 0}, {1, 1}));
	w.moves.Advance(0.4);
	TestTrue(TEXT("from the committed cell"), w.At(1, 1, 1));
	return true;
}

MOVE_TEST(Timing, SpeedPerActorAndChangeable) // 35, 36, 38
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	w.Add(2, 0, 1, 0.2);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.RequestMove(2, EDirection::Right);
	w.moves.Advance(0.2);
	TestTrue(TEXT("own speeds"), w.moves.IsMoving(1) && !w.moves.IsMoving(2));

	w.moves.SetSpeedScale(1, 2.0);
	w.moves.Advance(0.199);
	TestTrue(TEXT("change waits for the next step"), w.moves.IsMoving(1));
	w.moves.Advance(0.001);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.2);
	TestFalse(TEXT("twice as fast"), w.moves.IsMoving(1));

	w.moves.SetSpeedScale(1, 1.0);
	TestTrue(TEXT("durations"), w.moves.SetDurations(1, 0.4, 0.1));
	TestFalse(TEXT("zero scale"), w.moves.SetSpeedScale(1, 0.0));
	TestFalse(TEXT("negative scale"), w.moves.SetSpeedScale(1, -1.0));
	TestFalse(TEXT("negative duration"), w.moves.SetDurations(1, -1.0, 0.1));
	w.moves.RequestMove(1, EDirection::Right);
	TestTrue(TEXT("run mode"), w.moves.SetRunning(1, true));
	w.moves.Advance(0.399);
	TestTrue(TEXT("this step still walks, scale unchanged"), w.moves.IsMoving(1));
	w.moves.Advance(0.001);
	w.moves.RequestMove(1, EDirection::Down);
	w.moves.Advance(0.1);
	TestFalse(TEXT("running"), w.moves.IsMoving(1));
	return true;
}

MOVE_TEST(Timing, FrameRateIndependent) // 39
{
	FWorld a;
	FWorld b;
	for (FWorld* w : {&a, &b})
	{
		w->Add(1, 0, 0, 0.7);
		w->Add(2, 4, 4, 1.3);
		w->moves.RequestMove(1, EDirection::Right);
		w->moves.RequestMove(2, EDirection::Left);
	}
	a.moves.Advance(1.0);
	for (int i = 0; i < 60; ++i)
	{
		b.moves.Advance(1.0 / 60.0);
	}
	TestTrue(TEXT("same positions"), X(a, 1) == X(b, 1) && X(a, 2) == X(b, 2));
	TestEqual(TEXT("same events"), a.events.size(), b.events.size());
	return true;
}

MOVE_TEST(Timing, PauseStopsProgress) // 40
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.1);
	w.moves.SetPaused(true);
	w.moves.Advance(10.0);
	TestTrue(TEXT("frozen"), w.moves.IsMoving(1) && X(w, 1) == 0.25);
	TestEqual(TEXT("no new step"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Paused);
	w.moves.SetPaused(false);
	w.moves.Advance(0.1);
	TestTrue(TEXT("resumes where it was"), X(w, 1) == 0.5);
	return true;
}
