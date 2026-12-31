// Direction and orientation (feature 39, tests 41-50). Test 46 (interaction uses the facing) is in
// InteractionTests.
#include "Tests/MovementTestsHelper.h"

MOVE_TEST(Facing, InputSetsFacing) // 41, 50
{
	FWorld w;
	w.Add(1, 2, 2);
	for (const EDirection d : {EDirection::Up, EDirection::Left, EDirection::Right, EDirection::Down})
	{
		w.moves.RequestMove(1, d);
		TestEqual(TEXT("faces the step"), w.Facing(1), d);
	}
	return true;
}

MOVE_TEST(Facing, TurnsWhenBlocked) // 42
{
	FWorld w;
	w.Add(1, 0, 0);
	TestEqual(TEXT("blocked"), w.moves.RequestMove(1, EDirection::Up), EMoveResult::OutOfBounds);
	TestEqual(TEXT("turned"), w.Facing(1), EDirection::Up);
	return true;
}

MOVE_TEST(Facing, KeptWithoutInput) // 43
{
	FWorld w;
	w.Add(1, 2, 2);
	w.moves.RequestMove(1, EDirection::Left);
	w.moves.Advance(5.0);
	TestEqual(TEXT("kept"), w.Facing(1), EDirection::Left);
	return true;
}

MOVE_TEST(Facing, FourWayByDefault) // 44, 48
{
	FWorld w;
	w.Add(1, 2, 2);
	TestTrue(TEXT("cardinal"), w.moves.Face(1, EDirection::Left));
	TestFalse(TEXT("diagonal refused"), w.moves.Face(1, EDirection::UpLeft));
	TestFalse(TEXT("not a direction"), w.moves.Face(1, static_cast<EDirection>(9)));
	TestEqual(TEXT("unchanged"), w.Facing(1), EDirection::Left);
	return true;
}

MOVE_TEST(Facing, EightWayWhenEnabled) // 45
{
	FWorld w;
	w.Add(1, 2, 2, 0.0, true);
	TestTrue(TEXT("diagonal"), w.moves.Face(1, EDirection::UpLeft));
	TestEqual(TEXT("set"), w.Facing(1), EDirection::UpLeft);
	return true;
}

MOVE_TEST(Facing, TurnWithoutMoving) // 47, 49
{
	FWorld w;
	w.Add(1, 2, 2, 0.2);
	w.moves.Face(1, EDirection::Left);
	TestTrue(TEXT("did not move"), w.At(1, 2, 2));
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.1);
	TestTrue(TEXT("turns mid-step"), w.moves.Face(1, EDirection::Up));
	TestEqual(TEXT("facing changed"), w.Facing(1), EDirection::Up);
	double x = 0, y = 0;
	w.moves.GetVisualPosition(1, x, y);
	TestTrue(TEXT("step unchanged"), x == 2.5 && w.moves.IsMoving(1) && w.At(1, 3, 2));
	return true;
}
