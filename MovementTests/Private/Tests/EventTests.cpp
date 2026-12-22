// Movement events (feature 39, tests 101-104, 109, 110).
#include "Tests/MovementTestsHelper.h"

MOVE_TEST(Events, StartAndFinish) // 101, 102
{
	FWorld w;
	w.Add(1, 1, 1, 0.2);
	w.moves.RequestMove(1, EDirection::Down);
	TestEqual(TEXT("started at once"), w.Count(EMovementEvent::MoveStarted), 1);
	w.moves.Advance(0.1);
	TestEqual(TEXT("not finished yet"), w.Count(EMovementEvent::MoveFinished), 0);
	w.moves.Advance(0.1);
	TestEqual(TEXT("finished once"), w.Count(EMovementEvent::MoveFinished), 1);
	return true;
}

MOVE_TEST(Events, BlockedCarriesContext) // 103, 110
{
	FWorld w;
	w.Add(1, 0, 0);
	w.moves.RequestMove(1, EDirection::Left);
	const FMovementEvent& e = w.events.back();
	TestEqual(TEXT("type"), e.type, EMovementEvent::MoveBlocked);
	TestEqual(TEXT("actor"), e.actor, 1u);
	TestTrue(TEXT("source and destination"), e.from == FCell(0, 0) && e.to == FCell(-1, 0));
	TestEqual(TEXT("result"), e.result, EMoveResult::OutOfBounds);
	return true;
}

MOVE_TEST(Events, FacingChangedOnlyOnChange) // 104
{
	FWorld w;
	w.Add(1, 2, 2);
	w.moves.Face(1, EDirection::Down); // already facing down
	TestEqual(TEXT("none"), w.Count(EMovementEvent::FacingChanged), 0);
	w.moves.Face(1, EDirection::Left);
	TestEqual(TEXT("one"), w.Count(EMovementEvent::FacingChanged), 1);
	return true;
}

MOVE_TEST(Events, ManySubscribersAndReentry) // 109
{
	FWorld w;
	w.Add(1, 0, 0);
	int second = 0;
	const uint32 handle = w.moves.Subscribe([&](const FMovementEvent& e)
	{
		++second;
		if (e.type == EMovementEvent::MoveFinished && e.to.x == 1)
		{
			w.moves.RequestMove(1, EDirection::Right); // walk on from inside a callback
		}
	});
	w.moves.RequestMove(1, EDirection::Right);
	TestTrue(TEXT("walked twice"), w.At(1, 2, 0));
	TestEqual(TEXT("both heard everything"), second, static_cast<int>(w.events.size()));
	TestEqual(TEXT("in order"), w.events.back().type, EMovementEvent::MoveFinished);

	w.moves.Unsubscribe(handle);
	w.moves.RequestMove(1, EDirection::Right);
	TestTrue(TEXT("unsubscribed"), second < static_cast<int>(w.events.size()));
	return true;
}
