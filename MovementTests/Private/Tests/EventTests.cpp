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

	// Facing was already down, so there are exactly two events.
	TestEqual(TEXT("two events"), static_cast<int>(w.events.size()), 2);
	const EMovementEvent types[] = {EMovementEvent::MoveStarted, EMovementEvent::MoveFinished};
	for (size_t i = 0; i < 2 && i < w.events.size(); ++i)
	{
		const FMovementEvent& e = w.events[i];
		TestEqual(TEXT("type"), e.type, types[i]);
		TestEqual(TEXT("actor"), e.actor, 1u);
		TestTrue(TEXT("cells"), e.from == FCell(1, 1) && e.to == FCell(1, 2));
		TestEqual(TEXT("facing"), e.facing, EDirection::Down);
		TestEqual(TEXT("result"), e.result, EMoveResult::Started);
	}
	return true;
}

MOVE_TEST(Events, BlockedByAWallTurnsFirst) // 103, 104
{
	FWorld w;
	w.Add(1, 2, 2);
	w.grid.SetTileWeight(1, 2, FGrid::kImpassableWeight);
	w.moves.RequestMove(1, EDirection::Left);
	TestEqual(TEXT("two events"), static_cast<int>(w.events.size()), 2);
	TestEqual(TEXT("turn first"), w.events.front().type, EMovementEvent::FacingChanged);
	TestEqual(TEXT("new facing"), w.events.front().facing, EDirection::Left);
	TestTrue(TEXT("turns in place"), w.events.front().from == FCell(2, 2) && w.events.front().to == FCell(2, 2));
	TestEqual(TEXT("then blocked"), w.events.back().type, EMovementEvent::MoveBlocked);
	TestEqual(TEXT("reason"), w.events.back().result, EMoveResult::Blocked);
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

	const int heard = second;
	w.moves.Unsubscribe(handle);
	w.moves.RequestMove(1, EDirection::Right);
	TestEqual(TEXT("unsubscribed"), second, heard);
	TestEqual(TEXT("the other still hears"), static_cast<int>(w.events.size()), heard + 2);
	return true;
}
