// Interaction (feature 39, tests 46, 61-75, 77-80, 105, 106). Test 76 (the real dialog) is in BattlefieldGame.
#include "Tests/MovementTestsHelper.h"

namespace
{
enum EKind : int32
{
	Npc = 1,
	Sign,
	Door,
	Chest,
	Custom
};

FInteractionDef Def(EKind kind, const char* resource = "", bool stationary = false)
{
	FInteractionDef def;
	def.kind = kind;
	def.resource = resource;
	def.requiresStationary = stationary;
	return def;
}

// Actor 1 at (1,1) facing right.
struct FRoom : FWorld
{
	FRoom()
	{
		Add(1, 1, 1);
		moves.Face(1, EDirection::Right);
		events.clear();
	}

	bool Object(FThingId id, int32 x, int32 y, EKind kind = Sign, bool blocking = true)
	{
		FObjectDef def;
		def.id = id;
		def.cell = FCell(x, y);
		def.blocking = blocking;
		return moves.AddObject(def) && moves.SetInteraction(id, Def(kind));
	}
};
}

MOVE_TEST(Interaction, FacingAdjacent) // 46, 61, 62, 63
{
	FRoom w;
	w.Object(10, 2, 1);
	w.Object(11, 1, 2);
	TestEqual(TEXT("facing"), w.moves.Interact(1).target, 10u);
	w.moves.FinishInteraction(1);
	w.moves.Face(1, EDirection::Down);
	TestEqual(TEXT("turned"), w.moves.Interact(1).target, 11u);
	return true;
}

MOVE_TEST(Interaction, HandlerRuns) // 64, 75
{
	FRoom w;
	w.Object(10, 2, 1, Custom);
	int calls = 0;
	FInteractionDef def = Def(Custom, "lever");
	def.handler = [&](const FInteractionContext& context)
	{
		++calls;
		TestTrue(TEXT("context"), context.actor == 1 && context.target == 10 && context.kind == Custom &&
			context.resource == "lever");
		TestEqual(TEXT("no nesting"), w.moves.Interact(1).result, EInteractResult::Busy);
		return true;
	};
	w.moves.SetInteraction(10, def);
	TestEqual(TEXT("started"), w.moves.Interact(1).result, EInteractResult::Started);
	TestEqual(TEXT("once"), calls, 1);
	return true;
}

MOVE_TEST(Interaction, RangeAndWalls) // 65, 70
{
	FRoom w;
	TestEqual(TEXT("nothing"), w.moves.Interact(1).result, EInteractResult::NothingFound);
	w.Object(10, 3, 1);
	TestEqual(TEXT("two cells away"), w.moves.Interact(1).result, EInteractResult::NothingFound);
	FActorDef far;
	far.id = 2;
	far.cell = FCell(0, 3);
	far.facing = EDirection::Right;
	far.interactionRange = 3;
	w.moves.AddActor(far);
	w.Object(11, 3, 3);
	TestEqual(TEXT("in a longer range"), w.moves.FindInteractable(2), 11u);
	w.grid.SetTileWeight(1, 3, FGrid::kImpassableWeight);
	TestEqual(TEXT("not through a wall"), w.moves.FindInteractable(2), 0u);
	TestEqual(TEXT("unknown"), w.moves.Interact(9).result, EInteractResult::UnknownActor);
	return true;
}

MOVE_TEST(Interaction, SameCellAndPositionOnly) // 66, 67
{
	FRoom w;
	TestTrue(TEXT("a rug under the actor"), w.Object(10, 1, 1, Custom, false));
	TestEqual(TEXT("own cell"), w.moves.FindInteractable(1), 10u);
	w.grid.SetTileWeight(2, 1, FGrid::kImpassableWeight);
	TestTrue(TEXT("a sign on a wall"), w.Object(11, 2, 1, Sign, false));
	TestEqual(TEXT("facing wins over own cell"), w.moves.FindInteractable(1), 11u);
	FInteractionDef def = Def(Custom);
	def.fromSameCell = false;
	w.moves.SetInteraction(10, def);
	w.moves.RemoveObject(11);
	TestEqual(TEXT("not from the same cell"), w.moves.FindInteractable(1), 0u);
	return true;
}

MOVE_TEST(Interaction, ManyInOnePlace) // 68, 69
{
	FRoom w;
	w.Object(12, 2, 1, Sign, false);
	w.Object(11, 2, 1, Sign, false);
	TestEqual(TEXT("lowest id"), w.moves.FindInteractable(1), 11u);
	FInteractionDef important = Def(Sign);
	important.priority = 5;
	w.moves.SetInteraction(12, important);
	TestEqual(TEXT("priority first"), w.moves.FindInteractable(1), 12u);
	return true;
}

MOVE_TEST(Interaction, Npc) // 71
{
	FRoom w;
	w.Add(2, 2, 1);
	w.moves.SetInteraction(2, Def(Npc, "morel"));
	TestEqual(TEXT("talk"), w.moves.Interact(1).target, 2u);
	TestTrue(TEXT("kind"), !w.events.empty() && w.events.back().type == EMovementEvent::InteractionStarted &&
		w.events.back().kind == Npc);
	return true;
}

MOVE_TEST(Interaction, SignDoorChest) // 72, 73, 74
{
	FRoom w;
	std::string read;
	w.Object(10, 2, 1);
	FInteractionDef sign = Def(Sign, "welcome");
	sign.handler = [&](const FInteractionContext& c) { read = c.resource; return true; };
	w.moves.SetInteraction(10, sign);
	w.moves.Interact(1);
	TestEqual(TEXT("sign text"), read, std::string("welcome"));
	w.moves.FinishInteraction(1);
	w.moves.RemoveObject(10);

	w.Object(20, 2, 1, Door);
	FInteractionDef door = Def(Door);
	door.handler = [&](const FInteractionContext& c) { return w.moves.RemoveObject(c.target); };
	w.moves.SetInteraction(20, door);
	TestEqual(TEXT("closed"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	w.moves.Interact(1);
	w.moves.FinishInteraction(1);
	TestEqual(TEXT("open"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);

	bool opened = false;
	w.Object(30, 3, 1, Chest);
	FInteractionDef chest = Def(Chest);
	chest.handler = [&](const FInteractionContext&) { opened = true; return true; };
	w.moves.SetInteraction(30, chest);
	w.moves.Advance(1.0);
	w.moves.FinishInteraction(1);
	TestEqual(TEXT("chest started"), w.moves.Interact(1).result, EInteractResult::Started);
	TestTrue(TEXT("chest opened"), opened);
	return true;
}

MOVE_TEST(Interaction, NoDuplicates) // 77
{
	FRoom w;
	w.Object(10, 2, 1);
	w.Add(2, 3, 1);
	w.moves.Face(2, EDirection::Left);
	TestEqual(TEXT("first"), w.moves.Interact(1).result, EInteractResult::Started);
	TestEqual(TEXT("same actor"), w.moves.Interact(1).result, EInteractResult::Busy);
	TestEqual(TEXT("same target"), w.moves.Interact(2).result, EInteractResult::Busy);
	TestEqual(TEXT("one start"), w.Count(EMovementEvent::InteractionStarted), 1);
	return true;
}

MOVE_TEST(Interaction, StationaryLocksAndRestores) // 78, 79
{
	FRoom w;
	w.Object(10, 2, 1);
	w.moves.SetInteraction(10, Def(Npc, "", true));
	w.moves.Interact(1);
	TestEqual(TEXT("held still"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Locked);
	TestTrue(TEXT("finish"), w.moves.FinishInteraction(1));
	TestEqual(TEXT("free"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Started);
	TestFalse(TEXT("nothing left"), w.moves.FinishInteraction(1));
	return true;
}

MOVE_TEST(Interaction, FailureHarmsNothing) // 80
{
	FRoom w;
	w.Object(10, 2, 1);
	FInteractionDef locked = Def(Door, "", true);
	locked.handler = [](const FInteractionContext&) { return false; };
	w.moves.SetInteraction(10, locked);
	TestEqual(TEXT("refused"), w.moves.Interact(1).result, EInteractResult::Failed);
	TestFalse(TEXT("no session"), w.moves.IsInteracting(1));
	TestTrue(TEXT("no events"), w.events.empty());
	TestEqual(TEXT("still walks"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Started);
	return true;
}

MOVE_TEST(Interaction, Events) // 105, 106
{
	FRoom w;
	w.Object(10, 2, 1);
	w.moves.Interact(1);
	w.moves.FinishInteraction(1, false);
	TestEqual(TEXT("two"), static_cast<int>(w.events.size()), 2);
	const FMovementEvent& start = w.events.front();
	TestTrue(TEXT("start"), start.type == EMovementEvent::InteractionStarted && start.actor == 1 &&
		start.target == 10 && start.from == FCell(1, 1) && start.to == FCell(2, 1));
	const FMovementEvent& end = w.events.back();
	TestEqual(TEXT("finish"), end.type, EMovementEvent::InteractionFinished);
	TestEqual(TEXT("failed"), end.result, EMoveResult::Cancelled);
	return true;
}

MOVE_TEST(Interaction, DoorTogglesAndPickupFinishesItself) // 73
{
	FRoom w;
	w.Object(10, 2, 1, Door);
	TestTrue(TEXT("open"), w.moves.SetObjectBlocking(10, false));
	TestFalse(TEXT("passable"), w.grid.IsBlocked(2, 1));
	TestEqual(TEXT("still usable"), w.moves.FindInteractable(1), 10u);
	w.Add(2, 2, 1);
	TestFalse(TEXT("cannot close on an actor"), w.moves.SetObjectBlocking(10, true));
	w.moves.RemoveActor(2);
	TestTrue(TEXT("close"), w.moves.SetObjectBlocking(10, true) && w.grid.IsBlocked(2, 1));

	FInteractionDef pickup = Def(Custom, "", true);
	pickup.handler = [&](const FInteractionContext& c) { return w.moves.RemoveObject(c.target); };
	w.moves.SetInteraction(10, pickup);
	TestEqual(TEXT("picked up"), w.moves.Interact(1).result, EInteractResult::Started);
	TestTrue(TEXT("over at once"), !w.moves.IsInteracting(1) && !w.moves.IsLocked(1));
	TestEqual(TEXT("finished event"), w.Count(EMovementEvent::InteractionFinished), 1);
	return true;
}

MOVE_TEST(Interaction, RemovedActorEndsItsScript)
{
	FWorld w;
	w.Add(1, 0, 0, 0.5);
	w.moves.RunScript(1, {EDirection::Right});
	w.moves.RemoveActor(1);
	TestEqual(TEXT("told"), w.Count(EMovementEvent::ScriptFinished), 1);
	return true;
}

MOVE_TEST(Interaction, RemovedTargetOrMovingActor)
{
	FRoom w;
	w.Object(10, 2, 1);
	w.moves.SetInteraction(10, Def(Npc, "", true));
	w.moves.Interact(1);
	w.moves.RemoveObject(10);
	TestFalse(TEXT("session ended"), w.moves.IsInteracting(1));
	TestFalse(TEXT("lock released"), w.moves.IsLocked(1));
	TestFalse(TEXT("cell free"), w.grid.IsBlocked(2, 1));
	FObjectDef clash;
	clash.id = 1;
	clash.cell = FCell(4, 4);
	TestFalse(TEXT("id of an actor"), w.moves.AddObject(clash));
	FWorld moving;
	moving.Add(1, 0, 0, 0.5);
	moving.moves.RequestMove(1, EDirection::Right);
	TestEqual(TEXT("mid-step"), moving.moves.Interact(1).result, EInteractResult::Moving);
	return true;
}
