// Press, release and repeat (feature 39, tests 21-30, and 9 with real input).
#include "Tests/MovementTestsHelper.h"

namespace
{
// Walk 0.1 s, first repeat after 0.3 s, then every 0.1 s.
FInputConfig Config(EInputMode mode = EInputMode::Hold)
{
	FInputConfig config;
	config.mode = mode;
	config.initialDelay = 0.3;
	config.repeatDelay = 0.0;
	config.minInterval = 0.05;
	return config;
}

struct FRow : FWorld
{
	explicit FRow(EInputMode mode = EInputMode::Hold)
	{
		grid.SetTile(0, 0, 0, 0);
		moves.SetInputConfig(Config(mode));
		Add(1, 0, 0, 0.1);
	}

	int32 X() const
	{
		FCell cell;
		moves.GetCell(1, cell);
		return cell.x;
	}
};
}

MOVE_TEST(Input, PressMovesAtOnce) // 21, 22
{
	FRow w;
	TestEqual(TEXT("press"), w.moves.Press(1, EDirection::Right), EMoveResult::Started);
	TestEqual(TEXT("one step"), w.X(), 1);
	TestEqual(TEXT("unknown actor"), w.moves.Press(9, EDirection::Right), EMoveResult::UnknownActor);
	TestEqual(TEXT("no diagonal key"), w.moves.Press(1, EDirection::UpLeft), EMoveResult::Unsupported);
	return true;
}

MOVE_TEST(Input, ReleaseStops) // 23
{
	FRow w;
	w.moves.Press(1, EDirection::Right);
	w.moves.Advance(0.3);
	TestEqual(TEXT("repeated once"), w.X(), 2);
	w.moves.Release(1, EDirection::Right);
	w.moves.Advance(2.0);
	TestEqual(TEXT("no more steps"), w.X(), 2);
	return true;
}

MOVE_TEST(Input, HoldKeepsWalking) // 24, 27
{
	FRow w;
	w.moves.Press(1, EDirection::Right);
	w.moves.Advance(0.299);
	TestEqual(TEXT("waits the initial delay"), w.X(), 1);
	w.moves.Advance(0.001);
	TestEqual(TEXT("first repeat"), w.X(), 2);
	w.moves.Advance(0.2);
	TestEqual(TEXT("then at walking speed, no gap"), w.X(), 4);
	w.moves.Advance(2.0);
	TestEqual(TEXT("stops at the edge"), w.X(), 4);
	TestTrue(TEXT("blocked is reported, but not every frame"),
	         w.Count(EMovementEvent::MoveBlocked) > 0 && w.Count(EMovementEvent::MoveBlocked) <= 21);
	return true;
}

MOVE_TEST(Input, HoldOneLargeAdvanceEqualsManySmall) // 24, 39
{
	FRow a;
	FRow b;
	a.moves.Press(1, EDirection::Right);
	b.moves.Press(1, EDirection::Right);
	a.moves.Advance(0.55);
	for (int i = 0; i < 55; ++i)
	{
		b.moves.Advance(0.01);
	}
	TestEqual(TEXT("same cell"), a.X(), b.X());
	TestEqual(TEXT("same events"), a.events.size(), b.events.size());
	return true;
}

MOVE_TEST(Input, RepeatedPressesNeedNoRelease) // 25
{
	FRow w(EInputMode::Tap);
	for (int i = 0; i < 3; ++i)
	{
		TestEqual(TEXT("tap"), w.moves.Press(1, EDirection::Right), EMoveResult::Started);
		w.moves.Advance(0.1);
	}
	TestEqual(TEXT("three steps"), w.X(), 3);
	w.moves.Advance(2.0);
	TestEqual(TEXT("a tap holds nothing"), w.X(), 3);
	return true;
}

MOVE_TEST(Input, RepeatDelayIsConfigurable) // 26
{
	FRow w;
	FInputConfig config = Config();
	config.repeatDelay = 0.5;
	w.moves.SetInputConfig(config);
	w.moves.Press(1, EDirection::Right);
	w.moves.Advance(0.3);
	TestEqual(TEXT("first repeat"), w.X(), 2);
	w.moves.Advance(0.499);
	TestEqual(TEXT("waits"), w.X(), 2);
	w.moves.Advance(0.001);
	TestEqual(TEXT("second repeat"), w.X(), 3);
	return true;
}

MOVE_TEST(Input, RapidEventsAreLimited) // 28
{
	FRow w(EInputMode::Tap);
	w.Add(2, 0, 1, 0.0); // instant steps: only the limit slows it down
	TestEqual(TEXT("first"), w.moves.Press(2, EDirection::Right), EMoveResult::Started);
	TestEqual(TEXT("too soon"), w.moves.Press(2, EDirection::Right), EMoveResult::Throttled);
	w.moves.Advance(0.05);
	TestEqual(TEXT("later"), w.moves.Press(2, EDirection::Right), EMoveResult::Started);

	FRow held;
	held.moves.Press(1, EDirection::Right);
	for (int i = 0; i < 20; ++i)
	{
		TestEqual(TEXT("key repeat ignored"), held.moves.Press(1, EDirection::Right), EMoveResult::Held);
	}
	TestEqual(TEXT("still one step"), held.X(), 1);
	return true;
}

MOVE_TEST(Input, NewestDirectionWins) // 29, 9
{
	FRow w;
	w.moves.Press(1, EDirection::Right);
	w.moves.Press(1, EDirection::Down);
	w.moves.Advance(0.1);
	TestTrue(TEXT("down, one axis at a time"), w.At(1, 1, 1));
	w.moves.Release(1, EDirection::Down);
	w.moves.Advance(0.1);
	TestTrue(TEXT("back to right"), w.At(1, 2, 1));
	return true;
}

MOVE_TEST(Input, PriorityCanChange) // 30
{
	const auto WalkTwoKeys = [](EInputPriority priority, EDirection first, EDirection second, double wait = 0.3)
	{
		FRow w;
		FInputConfig config = Config();
		config.priority = priority;
		w.moves.SetInputConfig(config);
		w.moves.Press(1, first);
		w.moves.Press(1, second);
		w.moves.Advance(wait); // 0.3: the first repeat of the first key
		FCell cell;
		w.moves.GetCell(1, cell);
		return cell;
	};
	TestTrue(TEXT("oldest"), WalkTwoKeys(EInputPriority::Oldest, EDirection::Right, EDirection::Down) == FCell(2, 0));
	TestTrue(TEXT("vertical"),
	         WalkTwoKeys(EInputPriority::Vertical, EDirection::Down, EDirection::Right) == FCell(0, 2));
	TestTrue(TEXT("horizontal"),
	         WalkTwoKeys(EInputPriority::Horizontal, EDirection::Right, EDirection::Down) == FCell(2, 0));
	// The preferred axis wins also when it is the newer key, and Newest takes the newer one: it walks as soon as
	// the first key's step ends.
	TestTrue(TEXT("vertical, pressed second"),
	         WalkTwoKeys(EInputPriority::Vertical, EDirection::Right, EDirection::Down, 0.1) == FCell(1, 1));
	TestTrue(TEXT("horizontal, pressed second"),
	         WalkTwoKeys(EInputPriority::Horizontal, EDirection::Down, EDirection::Right, 0.1) == FCell(1, 1));
	TestTrue(TEXT("newest"),
	         WalkTwoKeys(EInputPriority::Newest, EDirection::Right, EDirection::Down, 0.1) == FCell(1, 1));
	return true;
}

MOVE_TEST(Input, InitialDelayIsConfigurable) // 27, 23
{
	FRow w;
	FInputConfig config = Config();
	config.initialDelay = 0.8;
	w.moves.SetInputConfig(config);
	w.moves.Press(1, EDirection::Right);
	w.moves.Advance(0.79);
	TestEqual(TEXT("still waiting"), w.X(), 1);
	w.moves.Advance(0.02);
	TestEqual(TEXT("repeats"), w.X(), 2);

	FRow early;
	early.moves.Press(1, EDirection::Right);
	early.moves.Advance(0.2);
	early.moves.Release(1, EDirection::Right);
	early.moves.Advance(2.0);
	TestEqual(TEXT("released before the delay"), early.X(), 1);
	return true;
}

MOVE_TEST(Input, PauseAndListeners) // 23, 40
{
	FRow w;
	w.moves.SetPaused(true);
	TestEqual(TEXT("paused"), w.moves.Press(1, EDirection::Right), EMoveResult::Paused);
	w.moves.Release(1, EDirection::Right);
	w.moves.SetPaused(false);
	w.moves.Advance(1.0);
	TestEqual(TEXT("released during the pause"), w.X(), 0);

	FRow kept;
	kept.moves.SetPaused(true);
	kept.moves.Press(1, EDirection::Right);
	kept.moves.SetPaused(false);
	kept.moves.Advance(0.05);
	TestEqual(TEXT("still held: press again"), kept.X(), 0);

	w.moves.Subscribe([&](const FMovementEvent& e)
	{
		if (e.type == EMovementEvent::MoveFinished)
		{
			w.moves.ReleaseAll(1);
		}
	});
	w.moves.Press(1, EDirection::Right);
	w.moves.Advance(2.0);
	TestEqual(TEXT("a listener can stop the walk"), w.X(), 1);
	return true;
}
