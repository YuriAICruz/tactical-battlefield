// Advanced pushing (feature 39, tests 91-98).
#include "Tests/MovementTestsHelper.h"

namespace
{
FObjectDef Block(FThingId id, int32 x, int32 y)
{
	FObjectDef def;
	def.id = id;
	def.cell = FCell(x, y);
	def.pushable = true;
	return def;
}

bool ObjectAt(const FWorld& w, FThingId id, int32 x, int32 y)
{
	FCell cell;
	return w.moves.GetObjectCell(id, cell) && cell == FCell(x, y) && w.grid.IsBlocked(x, y);
}

// The last PushFailed reason, or Started when there was none.
EMoveResult Why(const FWorld& w)
{
	EMoveResult reason = EMoveResult::Started;
	for (const FMovementEvent& e : w.events)
	{
		if (e.type == EMovementEvent::PushFailed)
		{
			reason = e.result;
		}
	}
	return reason;
}

// The actor turns that way and uses the interact button, which pushes.
EInteractResult Push(FWorld& w, FThingId actor, EDirection direction)
{
	w.moves.Face(actor, direction);
	return w.moves.Interact(actor).result;
}

EInteractResult Right(FWorld& w)
{
	return Push(w, 1, EDirection::Right);
}
}

MOVE_TEST(AdvancedPush, Chain) // 91
{
	FWorld w;
	FActorDef strong;
	strong.id = 1;
	strong.cell = FCell(0, 0);
	strong.strength = 2; // a row weighs the sum of its objects
	w.moves.AddActor(strong);
	w.moves.AddObject(Block(10, 1, 0));
	w.moves.AddObject(Block(11, 2, 0));
	TestEqual(TEXT("off by default"), Right(w), EInteractResult::PushFailed);
	w.moves.SetMaxPushChain(2);
	TestEqual(TEXT("two"), Right(w), EInteractResult::Pushed);
	TestTrue(TEXT("all moved"), w.At(1, 1, 0) && ObjectAt(w, 10, 2, 0) && ObjectAt(w, 11, 3, 0));
	TestEqual(TEXT("an event each"), w.Count(EMovementEvent::ObjectPushed), 2);
	return true;
}

MOVE_TEST(AdvancedPush, ChainAllOrNothing) // 92
{
	FWorld w;
	w.Add(1, 0, 0);
	w.moves.SetMaxPushChain(3);
	w.moves.AddObject(Block(10, 1, 0));
	FObjectDef stuck = Block(11, 2, 0);
	stuck.movable = false;
	w.moves.AddObject(stuck);
	TestEqual(TEXT("second stuck"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("why"), Why(w), EMoveResult::Immovable);
	TestTrue(TEXT("nothing moved"), w.At(1, 0, 0) && ObjectAt(w, 10, 1, 0) && ObjectAt(w, 11, 2, 0));
	w.moves.SetObjectMovable(11, true);
	w.moves.AddObject(Block(12, 3, 0));
	w.moves.AddObject(Block(13, 4, 0));
	TestEqual(TEXT("too long"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("blocked"), Why(w), EMoveResult::Blocked);
	TestTrue(TEXT("still nothing"), ObjectAt(w, 10, 1, 0) && ObjectAt(w, 12, 3, 0));
	return true;
}

MOVE_TEST(AdvancedPush, HeavyNeedsStrengthOrHelp) // 93, 96
{
	FWorld w;
	w.Add(1, 0, 1);
	FObjectDef boulder = Block(10, 1, 1);
	boulder.weight = 2;
	w.moves.AddObject(boulder);
	TestEqual(TEXT("alone"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("why"), Why(w), EMoveResult::TooHeavy);
	w.Add(2, 1, 0); // above the boulder, facing down
	w.moves.Lock(2, ELockReason::Dialog);
	TestEqual(TEXT("a busy helper does not count"), Right(w), EInteractResult::PushFailed);
	w.moves.Unlock(2, ELockReason::Dialog);
	TestEqual(TEXT("with help"), Right(w), EInteractResult::Pushed);
	TestTrue(TEXT("moved"), ObjectAt(w, 10, 2, 1) && w.At(2, 1, 0));
	return true;
}

MOVE_TEST(AdvancedPush, DirectionAndFloor) // 94, 95
{
	FWorld w;
	w.Add(1, 0, 0);
	FObjectDef cart = Block(10, 1, 0);
	cart.pushDirections = DirectionBit(EDirection::Down);
	w.moves.AddObject(cart);
	TestEqual(TEXT("wrong side"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("why"), Why(w), EMoveResult::NotAllowed);
	w.moves.RemoveObject(10);

	FObjectDef raft = Block(11, 1, 0);
	raft.allowedTags = {7};
	w.moves.AddObject(raft);
	TestEqual(TEXT("dry floor"), Right(w), EInteractResult::PushFailed);
	w.grid.SetTileTag(2, 0, 7);
	TestEqual(TEXT("water"), Right(w), EInteractResult::Pushed);
	TestTrue(TEXT("on the water"), ObjectAt(w, 11, 2, 0));
	cart.cell = FCell(1, 1);
	w.moves.AddObject(cart);
	w.moves.Teleport(1, FCell(1, 0));
	TestEqual(TEXT("allowed side"), Push(w, 1, EDirection::Down), EInteractResult::Pushed);
	TestTrue(TEXT("cart down"), ObjectAt(w, 10, 1, 2));
	return true;
}

MOVE_TEST(AdvancedPush, LockedAndCondition) // 96, 97
{
	FWorld w;
	w.Add(1, 0, 0);
	bool open = false;
	FObjectDef block = Block(10, 1, 0);
	block.locked = true;
	block.condition = [&](const FPushContext& c) { return open && c.actor == 1 && c.to == FCell(2, 0); };
	w.moves.AddObject(block);
	TestEqual(TEXT("locked"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("why locked"), Why(w), EMoveResult::Locked);
	w.moves.SetObjectLocked(10, false);
	TestEqual(TEXT("condition"), Right(w), EInteractResult::PushFailed);
	TestEqual(TEXT("why refused"), Why(w), EMoveResult::NotAllowed);
	open = true;
	TestEqual(TEXT("open"), Right(w), EInteractResult::Pushed);
	TestTrue(TEXT("pushed"), ObjectAt(w, 10, 2, 0));
	return true;
}

MOVE_TEST(AdvancedPush, TwoPushersAndStrength) // 93
{
	FWorld w;
	FActorDef strong;
	strong.id = 1;
	strong.cell = FCell(0, 0);
	strong.strength = 3;
	w.moves.AddActor(strong);
	w.Add(2, 0, 2);
	FObjectDef left = Block(10, 1, 0);
	left.weight = 3;
	FObjectDef right = Block(11, 1, 2);
	right.weight = 3;
	w.moves.AddObject(left);
	w.moves.AddObject(right);
	TestEqual(TEXT("weak one"), Push(w, 2, EDirection::Right), EInteractResult::PushFailed);
	TestEqual(TEXT("strong one"), Right(w), EInteractResult::Pushed);
	TestTrue(TEXT("only his"), ObjectAt(w, 10, 2, 0) && ObjectAt(w, 11, 1, 2));
	return true;
}

MOVE_TEST(AdvancedPush, SpecialCellEvent) // 98
{
	FWorld w;
	w.Add(1, 0, 0);
	w.moves.AddObject(Block(10, 1, 0));
	w.grid.SetTileTag(2, 0, 9); // a pressure plate
	int plate = 0;
	w.moves.Subscribe([&](const FMovementEvent& e)
	{
		plate += e.type == EMovementEvent::PushFinished && e.kind == 9 && e.target == 10;
	});
	Right(w);
	TestEqual(TEXT("pressed once"), plate, 1);
	return true;
}
