// Restrictions, scripted movement and actor kinds (feature 39, tests 51-60).
#include "Tests/MovementTestsHelper.h"

namespace
{
const std::vector<EDirection> kTwoRight = {EDirection::Right, EDirection::Right};

bool AddNpc(FWorld& w, FThingId id, int32 x, int32 y, bool canMove = true)
{
	FActorDef def;
	def.id = id;
	def.cell = FCell(x, y);
	def.walkDuration = 0.0;
	def.control = EControl::Npc;
	def.canMove = canMove;
	return w.moves.AddActor(def);
}
}

MOVE_TEST(Lock, EnableAndDisable) // 51, 56
{
	FWorld w;
	w.Add(1, 0, 0);
	for (const ELockReason reason : {ELockReason::Disabled, ELockReason::Interaction})
	{
		w.moves.Lock(1, reason);
		TestEqual(TEXT("press"), w.moves.Press(1, EDirection::Right), EMoveResult::Locked);
		TestEqual(TEXT("request"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Locked);
		TestTrue(TEXT("unlock"), w.moves.Unlock(1, reason));
	}
	TestFalse(TEXT("unbalanced"), w.moves.Unlock(1, ELockReason::Disabled));
	TestEqual(TEXT("free again"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	return true;
}

MOVE_TEST(Lock, DialogAndCutscene) // 52-55
{
	FWorld w;
	w.Add(1, 0, 0);
	w.moves.LockAll(ELockReason::Dialog);
	w.moves.LockAll(ELockReason::Cutscene);
	w.Add(2, 0, 1); // added during the dialog
	TestEqual(TEXT("locked"), w.moves.Press(1, EDirection::Right), EMoveResult::Locked);
	TestEqual(TEXT("newcomer too"), w.moves.RequestMove(2, EDirection::Right), EMoveResult::Locked);
	w.moves.UnlockAll(ELockReason::Cutscene);
	TestTrue(TEXT("the dialog still holds"), w.moves.IsLocked(1));
	w.moves.UnlockAll(ELockReason::Dialog);
	TestEqual(TEXT("restored"), w.moves.Press(1, EDirection::Right), EMoveResult::Started);
	TestFalse(TEXT("unbalanced"), w.moves.UnlockAll(ELockReason::Dialog));
	return true;
}

MOVE_TEST(Lock, LockDropsHeldKeys) // 52, 53
{
	FWorld w;
	w.Add(1, 0, 0, 0.1);
	w.moves.Press(1, EDirection::Right);
	w.moves.Lock(1, ELockReason::Dialog);
	w.moves.Unlock(1, ELockReason::Dialog);
	w.moves.Advance(2.0);
	TestTrue(TEXT("no walking after the talk"), w.At(1, 1, 0));
	return true;
}

MOVE_TEST(Lock, ScriptOverridesInput) // 57, 58
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	TestEqual(TEXT("run"), w.moves.RunScript(1, kTwoRight), EMoveResult::Started);
	TestEqual(TEXT("press refused"), w.moves.Press(1, EDirection::Down), EMoveResult::Scripted);
	TestEqual(TEXT("request refused"), w.moves.RequestMove(1, EDirection::Down), EMoveResult::Scripted);
	w.moves.Advance(1.0);
	TestTrue(TEXT("walked the script"), w.At(1, 2, 0));
	TestEqual(TEXT("finished once"), w.Count(EMovementEvent::ScriptFinished), 1);
	TestEqual(TEXT("to the end"), w.events.back().result, EMoveResult::Started);
	TestFalse(TEXT("over"), w.moves.IsScripted(1));
	return true;
}

MOVE_TEST(Lock, InterruptibleScript) // 58
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	w.moves.RunScript(1, kTwoRight, true);
	w.moves.Advance(0.2);
	w.moves.Advance(0.2);
	w.moves.RunScript(1, {EDirection::Down, EDirection::Down}, true);
	w.moves.Advance(0.1); // mid-step
	TestEqual(TEXT("player takes over"), w.moves.Press(1, EDirection::Left), EMoveResult::Busy);
	TestFalse(TEXT("script gone"), w.moves.IsScripted(1));
	TestEqual(TEXT("cancelled"), w.Count(EMovementEvent::ScriptFinished), 2);
	w.moves.Advance(0.1);
	TestTrue(TEXT("the step under way ends, then the player's starts"), w.At(1, 1, 1));
	return true;
}

MOVE_TEST(Lock, ScriptsWalkInCutscenesAndWaitWhenDisabled) // 54, 57
{
	FWorld w;
	AddNpc(w, 1, 0, 0);
	w.moves.LockAll(ELockReason::Cutscene);
	w.moves.RunScript(1, kTwoRight);
	TestTrue(TEXT("instant script in a cutscene"), w.At(1, 2, 0));

	w.moves.Lock(1, ELockReason::Disabled);
	w.moves.RunScript(1, {EDirection::Down});
	TestTrue(TEXT("waits"), w.At(1, 2, 0) && w.moves.IsScripted(1));
	w.moves.Unlock(1, ELockReason::Disabled);
	w.moves.Advance(0.1);
	TestTrue(TEXT("resumes"), w.At(1, 2, 1) && !w.moves.IsScripted(1));
	return true;
}

MOVE_TEST(Lock, LocksOnARunningScript) // 52, 54, 56
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	w.moves.RunScript(1, {EDirection::Right, EDirection::Right, EDirection::Right});
	w.moves.LockAll(ELockReason::Dialog);
	w.moves.Advance(0.2);
	TestTrue(TEXT("a dialog does not stop it"), w.At(1, 2, 0));
	w.moves.Lock(1, ELockReason::Interaction);
	w.moves.Advance(2.0);
	TestTrue(TEXT("an interaction does, between steps"), w.At(1, 2, 0) && w.moves.IsScripted(1));
	TestFalse(TEXT("Unlock does not release a LockAll"), w.moves.Unlock(1, ELockReason::Dialog));
	w.moves.Unlock(1, ELockReason::Interaction);
	w.moves.Advance(0.2);
	TestTrue(TEXT("goes on"), w.At(1, 3, 0));
	TestTrue(TEXT("teleport cancels"), w.moves.Teleport(1, {0, 1}) && !w.moves.IsScripted(1));
	return true;
}

MOVE_TEST(Lock, PressDetails) // 52, 58
{
	FWorld w;
	w.Add(1, 0, 0, 0.2);
	w.moves.SetPaused(true);
	w.moves.Lock(1, ELockReason::Dialog);
	TestEqual(TEXT("locked wins over paused"), w.moves.Press(1, EDirection::Right), EMoveResult::Locked);
	w.moves.Unlock(1, ELockReason::Dialog);
	w.moves.SetPaused(false);
	w.moves.Advance(1.0);
	TestTrue(TEXT("no key was kept"), w.At(1, 0, 0));

	FInputConfig config;
	config.mode = EInputMode::Tap;
	w.moves.SetInputConfig(config);
	w.moves.RunScript(1, {EDirection::Right, EDirection::Right}, true);
	TestEqual(TEXT("tap mid-step"), w.moves.Press(1, EDirection::Down), EMoveResult::Queued);
	TestFalse(TEXT("a kept tap ends the script"), w.moves.IsScripted(1));

	config.mode = EInputMode::Hold;
	w.moves.SetInputConfig(config);
	w.moves.Subscribe([&](const FMovementEvent& e)
	{
		if (e.type == EMovementEvent::ScriptFinished)
		{
			w.moves.Lock(1, ELockReason::Dialog);
		}
	});
	w.moves.RunScript(1, {EDirection::Right, EDirection::Right}, true);
	TestEqual(TEXT("a lock from the listener counts"), w.moves.Press(1, EDirection::Down), EMoveResult::Locked);
	return true;
}

MOVE_TEST(Lock, BlockedScriptEnds) // 57
{
	FWorld w;
	w.Add(1, 3, 0);
	w.moves.RunScript(1, {EDirection::Right, EDirection::Right, EDirection::Down});
	TestTrue(TEXT("stops at the edge"), w.At(1, 4, 0) && !w.moves.IsScripted(1));
	TestEqual(TEXT("why"), w.events.back().result, EMoveResult::OutOfBounds);
	TestEqual(TEXT("no diagonals"), w.moves.RunScript(1, {EDirection::UpRight}), EMoveResult::Unsupported);
	return true;
}

MOVE_TEST(Lock, NonPlayerActors) // 59
{
	FWorld w;
	AddNpc(w, 1, 0, 0);
	TestEqual(TEXT("no player control"), w.moves.Press(1, EDirection::Right), EMoveResult::NotControllable);
	TestEqual(TEXT("game code moves it"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Started);
	return true;
}

MOVE_TEST(Lock, ImmovableActors) // 60
{
	FWorld w;
	AddNpc(w, 1, 0, 0, false);
	TestEqual(TEXT("request"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Immovable);
	TestEqual(TEXT("script"), w.moves.RunScript(1, kTwoRight), EMoveResult::Immovable);
	TestFalse(TEXT("teleport"), w.moves.Teleport(1, {2, 2}));
	TestTrue(TEXT("can still turn"), w.moves.Face(1, EDirection::Left));
	TestTrue(TEXT("never left"), w.At(1, 0, 0));
	return true;
}
