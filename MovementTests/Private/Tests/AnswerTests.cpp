// The behaviour chosen in docs/features/39-movement-questions.md (second round).
#include "Tests/MovementTestsHelper.h"

#include <limits>

namespace
{
constexpr double kInfinity = std::numeric_limits<double>::infinity();

FInputConfig Tap()
{
	FInputConfig config;
	config.mode = EInputMode::Tap;
	return config;
}

bool Crate(FWorld& w, FThingId id, int32 x, int32 y, int32 weight = 1)
{
	FObjectDef def;
	def.id = id;
	def.cell = FCell(x, y);
	def.pushable = true;
	def.weight = weight;
	return w.moves.AddObject(def);
}
}

MOVE_TEST(Answers, WalkingIntoAnObjectDoesNotPush) // Q20
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, 10, 1, 0);
	TestEqual(TEXT("blocked"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestEqual(TEXT("no push"), w.Count(EMovementEvent::ObjectPushed), 0);
	const FInteractionResult result = w.moves.Interact(1);
	TestEqual(TEXT("interact pushes"), result.result, EInteractResult::Pushed);
	TestEqual(TEXT("the crate"), result.target, FThingId(10));
	FCell cell;
	w.moves.GetObjectCell(10, cell);
	TestTrue(TEXT("crate moved"), cell == FCell(2, 0));
	TestTrue(TEXT("actor follows"), w.At(1, 1, 0));
	return true;
}

MOVE_TEST(Answers, InteractionWinsOverPush) // Q20
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, 10, 1, 0);
	w.moves.Face(1, EDirection::Right);
	w.moves.SetInteraction(10, FInteractionDef());
	TestEqual(TEXT("talks"), w.moves.Interact(1).result, EInteractResult::Started);
	TestEqual(TEXT("no push"), w.Count(EMovementEvent::ObjectPushed), 0);
	return true;
}

MOVE_TEST(Answers, PushRefusals) // Q20
{
	FWorld w;
	w.Add(1, 3, 0);
	Crate(w, 10, 4, 0);
	w.moves.Face(1, EDirection::Right);
	TestEqual(TEXT("no room behind"), w.moves.Interact(1).result, EInteractResult::PushFailed);
	TestEqual(TEXT("event"), w.Count(EMovementEvent::PushFailed), 1);
	w.moves.Face(1, EDirection::Down);
	TestEqual(TEXT("nothing there"), w.moves.Interact(1).result, EInteractResult::NothingFound);
	return true;
}

MOVE_TEST(Answers, ARowWeighsTheSum) // Q24
{
	FWorld w;
	FActorDef strong;
	strong.id = 1;
	strong.cell = FCell(0, 0);
	strong.strength = 2;
	strong.walkDuration = 0.0;
	w.moves.AddActor(strong);
	Crate(w, 10, 1, 0);
	Crate(w, 11, 2, 0, 2);
	w.moves.SetMaxPushChain(2);
	w.moves.Face(1, EDirection::Right);
	TestEqual(TEXT("1 + 2 is too heavy for 2"), w.moves.Interact(1).result, EInteractResult::PushFailed);
	TestEqual(TEXT("why"), w.events.back().result, EMoveResult::TooHeavy);
	return true;
}

MOVE_TEST(Answers, ASaveRebuildsAnEmptyWorld) // Q28
{
	FWorld w;
	w.Add(1, 0, 0, 0.3);
	Crate(w, 10, 0, 1);
	FInteractionDef sign;
	sign.kind = 7;
	sign.resource = "note";
	Crate(w, 11, 2, 0);
	w.moves.SetInteraction(11, sign);
	const FMovementSnapshot saved = w.moves.Save();

	FWorld other;
	TestTrue(TEXT("loads with nothing added"), other.moves.Load(saved));
	TestTrue(TEXT("actor is back"), other.At(1, 0, 0));
	TestEqual(TEXT("pushes the saved crate"), other.moves.Interact(1).result, EInteractResult::Pushed);
	TestTrue(TEXT("with the saved step time"), other.moves.IsMoving(1));
	other.moves.Advance(0.3);
	other.moves.Teleport(1, FCell(1, 0));
	other.moves.Face(1, EDirection::Right);
	TestEqual(TEXT("the interaction is back"), other.moves.Interact(1).result, EInteractResult::Started);
	TestEqual(TEXT("with its kind"), other.events.back().kind, 7);
	return true;
}

MOVE_TEST(Answers, ALoadKeepsTheClientsFunctions) // Q28
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, 10, 1, 0);
	int calls = 0;
	FInteractionDef sign;
	sign.handler = [&calls](const FInteractionContext&)
	{
		++calls;
		return true;
	};
	w.moves.SetInteraction(10, sign);
	const FMovementSnapshot saved = w.moves.Save();
	TestFalse(TEXT("no function in a save"), static_cast<bool>(saved.interactions.front().def.handler));
	TestTrue(TEXT("load"), w.moves.Load(saved));
	w.moves.Face(1, EDirection::Right);
	w.moves.Interact(1);
	TestEqual(TEXT("handler kept"), calls, 1);
	return true;
}

MOVE_TEST(Answers, ASaveWithBadDefinitionsChangesNothing) // Q28
{
	FWorld w;
	w.Add(1, 0, 0);
	FMovementSnapshot saved = w.moves.Save();
	saved.actors.front().def.walkDuration = kInfinity;
	FWorld other;
	TestFalse(TEXT("endless step"), other.moves.Load(saved));
	saved.actors.front().def.walkDuration = 0.1;
	saved.actors.front().def.id = 2;
	TestFalse(TEXT("ids disagree"), other.moves.Load(saved));
	FCell cell;
	TestFalse(TEXT("nothing added"), other.moves.GetCell(1, cell));
	return true;
}

MOVE_TEST(Answers, NegativeStepTimesAreRejected) // Q4
{
	FWorld w;
	FActorDef def;
	def.id = 1;
	def.walkDuration = -1.0;
	TestFalse(TEXT("walk"), w.moves.AddActor(def));
	def.walkDuration = 0.1;
	def.runDuration = -1.0;
	TestFalse(TEXT("run"), w.moves.AddActor(def));
	def.runDuration = 0.1;
	TestTrue(TEXT("added"), w.moves.AddActor(def));
	FMovementSnapshot saved = w.moves.Save();
	saved.actors.front().def.walkDuration = -1.0;
	FWorld other;
	TestFalse(TEXT("nor from a save"), other.moves.Load(saved));
	return true;
}

MOVE_TEST(Answers, ALoadKeepsAnInteractionTheSaveDoesNotHave) // Q28
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, 10, 1, 0);
	const FMovementSnapshot saved = w.moves.Save(); // before the crate could talk
	int calls = 0;
	FInteractionDef sign;
	sign.handler = [&calls](const FInteractionContext&)
	{
		++calls;
		return true;
	};
	w.moves.SetInteraction(10, sign);
	TestTrue(TEXT("load"), w.moves.Load(saved));
	w.moves.Face(1, EDirection::Right);
	TestEqual(TEXT("still talks"), w.moves.Interact(1).result, EInteractResult::Started);
	TestEqual(TEXT("handler kept"), calls, 1);
	return true;
}

MOVE_TEST(Answers, SpeedAlsoAppliesToAPushedObject) // Q8
{
	FWorld w;
	w.Add(1, 0, 0, 1.0);
	Crate(w, 10, 1, 0);
	w.moves.Face(1, EDirection::Right);
	w.moves.Interact(1);
	w.moves.Advance(0.5);
	w.moves.SetSpeedScale(1, 2.0);
	double x = 0.0;
	double y = 0.0;
	w.moves.GetVisualPosition(10, x, y);
	TestEqual(TEXT("no jump"), x, 1.5);
	w.moves.Advance(0.25);
	w.moves.GetVisualPosition(10, x, y);
	TestEqual(TEXT("arrived with the actor"), x, 2.0);
	TestEqual(TEXT("and said so"), w.Count(EMovementEvent::PushFinished), 1);
	return true;
}

MOVE_TEST(Answers, ALoadKeepsAnObjectsCondition) // Q28
{
	FWorld w;
	w.Add(1, 0, 0);
	FObjectDef def;
	def.id = 10;
	def.cell = FCell(1, 0);
	def.pushable = true;
	def.condition = [](const FPushContext&) { return false; };
	w.moves.AddObject(def);
	TestTrue(TEXT("load"), w.moves.Load(w.moves.Save()));
	w.moves.Face(1, EDirection::Right);
	TestEqual(TEXT("still refuses"), w.moves.Interact(1).result, EInteractResult::PushFailed);
	return true;
}

MOVE_TEST(Answers, HugeTimesAreRejected) // Q4
{
	FWorld w;
	w.Add(1, 0, 0, 1.0);
	TestFalse(TEXT("advance over an hour"), w.moves.Advance(3601.0));
	TestFalse(TEXT("advance forever"), w.moves.Advance(kInfinity));
	TestFalse(TEXT("advance backwards"), w.moves.Advance(-1.0));
	TestTrue(TEXT("an hour is fine"), w.moves.Advance(3600.0));
	TestTrue(TEXT("nothing is fine"), w.moves.Advance(0.0));
	TestFalse(TEXT("step time over an hour"), w.moves.SetDurations(1, 3601.0, 0.1));
	TestFalse(TEXT("run time forever"), w.moves.SetDurations(1, 0.1, kInfinity));
	TestFalse(TEXT("scale makes a step over an hour"), w.moves.SetSpeedScale(1, 1.0 / 7200.0));
	FInputConfig config;
	config.initialDelay = 3601.0;
	TestFalse(TEXT("delay over an hour"), w.moves.SetInputConfig(config));
	TestEqual(TEXT("the old config stays"), w.moves.GetInputConfig().initialDelay, FInputConfig().initialDelay);
	FActorDef def;
	def.id = 2;
	def.cell = FCell(1, 1);
	def.walkDuration = kInfinity;
	TestFalse(TEXT("actor with an endless step"), w.moves.AddActor(def));
	return true;
}

MOVE_TEST(Answers, SpeedAppliesAtOnce) // Q8
{
	FWorld w;
	w.Add(1, 0, 0, 1.0);
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.Advance(0.5);
	TestTrue(TEXT("twice as fast"), w.moves.SetSpeedScale(1, 2.0));
	double x = 0.0;
	double y = 0.0;
	w.moves.GetVisualPosition(1, x, y);
	TestEqual(TEXT("no jump"), x, 0.5);
	w.moves.Advance(0.25);
	TestFalse(TEXT("the rest took half as long"), w.moves.IsMoving(1));
	w.moves.RequestMove(1, EDirection::Right);
	w.moves.SetDurations(1, 0.0, 0.0);
	TestFalse(TEXT("instant ends the step"), w.moves.IsMoving(1));
	TestEqual(TEXT("and says so"), w.Count(EMovementEvent::MoveFinished), 2);
	return true;
}

MOVE_TEST(Answers, PressAgainAfterAPause) // Q10
{
	FWorld w;
	w.Add(1, 0, 0, 0.1);
	w.moves.Press(1, EDirection::Down);
	w.moves.SetPaused(true);
	TestEqual(TEXT("pressed while paused"), w.moves.Press(1, EDirection::Right), EMoveResult::Paused);
	w.moves.SetPaused(false);
	w.moves.Advance(2.0);
	TestTrue(TEXT("only the step already started"), w.At(1, 0, 1));
	return true;
}

MOVE_TEST(Answers, OneTapIsKept) // Q13
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	w.moves.SetInputConfig(Tap());
	w.moves.Press(1, EDirection::Right);
	TestEqual(TEXT("kept"), w.moves.Press(1, EDirection::Right), EMoveResult::Queued);
	TestEqual(TEXT("the last one wins"), w.moves.Press(1, EDirection::Down), EMoveResult::Queued);
	w.moves.Advance(0.2);
	TestTrue(TEXT("walks after the step"), w.At(1, 1, 1));
	w.moves.Advance(1.0);
	TestTrue(TEXT("only one"), w.At(1, 1, 1));
	return true;
}

MOVE_TEST(Answers, AKeptTapIsDroppedByALock) // Q13, Q15
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	w.moves.SetInputConfig(Tap());
	w.moves.Press(1, EDirection::Right);
	w.moves.Press(1, EDirection::Down);
	w.moves.Lock(1, ELockReason::Dialog);
	w.moves.Unlock(1, ELockReason::Dialog);
	w.moves.Advance(1.0);
	TestTrue(TEXT("dropped"), w.At(1, 1, 0));
	w.moves.Press(1, EDirection::Right);
	w.moves.Press(1, EDirection::Down);
	w.moves.SetPaused(true);
	w.moves.SetPaused(false);
	w.moves.Advance(1.0);
	TestTrue(TEXT("a pause drops it too"), w.At(1, 2, 0));
	return true;
}
