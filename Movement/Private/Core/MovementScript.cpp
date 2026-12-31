// Locks and scripted movement.
#include "Core/MovementInternal.h"

using namespace MovementInternal;

// Whether the actor may start a step it was asked for (not a scripted one).
EMoveResult FMovementCore::Gate(const FActor& actor, bool playerInput) const
{
	if (!actor.def.canMove)
	{
		return EMoveResult::Immovable;
	}
	if (playerInput && actor.def.control != EControl::Player)
	{
		return EMoveResult::NotControllable;
	}
	if (IsLocked(actor.def.id))
	{
		return EMoveResult::Locked;
	}
	if (actor.scripted && !actor.scriptInterruptible)
	{
		return EMoveResult::Scripted;
	}
	return EMoveResult::Started;
}

bool FMovementCore::Lock(FThingId id, ELockReason reason)
{
	FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return false;
	}
	++actor->locks[static_cast<size_t>(reason)];
	actor->held.clear(); // the player presses again after the lock
	actor->queued.reset();
	return true;
}

bool FMovementCore::Unlock(FThingId id, ELockReason reason)
{
	FActor* actor = Find(id);
	if (actor == nullptr || actor->locks[static_cast<size_t>(reason)] == 0)
	{
		return false;
	}
	--actor->locks[static_cast<size_t>(reason)];
	return true;
}

void FMovementCore::LockAll(ELockReason reason)
{
	++mLocks[static_cast<size_t>(reason)];
	for (auto& [id, actor] : mActors)
	{
		actor->held.clear();
		actor->queued.reset();
	}
}

bool FMovementCore::UnlockAll(ELockReason reason)
{
	const size_t index = static_cast<size_t>(reason);
	if (mLocks[index] == 0)
	{
		return false;
	}
	--mLocks[index];
	return true;
}

bool FMovementCore::IsLocked(FThingId id) const
{
	const FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return false;
	}
	for (size_t i = 0; i < kLockReasons; ++i)
	{
		if (actor->locks[i] != 0 || mLocks[i] != 0)
		{
			return true;
		}
	}
	return false;
}

// Scripts walk through dialogs and cutscenes; a disabled or interacting actor waits.
bool FMovementCore::ScriptHeldBack(const FActor& actor) const
{
	const size_t disabled = static_cast<size_t>(ELockReason::Disabled);
	const size_t interaction = static_cast<size_t>(ELockReason::Interaction);
	return actor.locks[disabled] != 0 || mLocks[disabled] != 0 || actor.locks[interaction] != 0 ||
		mLocks[interaction] != 0;
}

EMoveResult FMovementCore::RunScript(FThingId id, const std::vector<EDirection>& steps, bool playerMayInterrupt)
{
	FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return EMoveResult::UnknownActor;
	}
	if (!actor->def.canMove)
	{
		return EMoveResult::Immovable;
	}
	for (const EDirection direction : steps)
	{
		if (!Supports(false, direction))
		{
			return EMoveResult::Unsupported;
		}
	}
	EndScript(*actor, EMoveResult::Cancelled);
	actor->held.clear();
	actor->queued.reset();
	actor->script.assign(steps.begin(), steps.end());
	actor->scripted = true;
	actor->scriptInterruptible = playerMayInterrupt;
	StepScript(*actor);
	Dispatch();
	return EMoveResult::Started;
}

bool FMovementCore::CancelScript(FThingId id)
{
	FActor* actor = Find(id);
	const bool scripted = actor != nullptr && actor->scripted;
	if (scripted)
	{
		EndScript(*actor, EMoveResult::Cancelled);
		Dispatch();
	}
	return scripted;
}

bool FMovementCore::IsScripted(FThingId id) const
{
	const FActor* actor = Find(id);
	return actor != nullptr && actor->scripted;
}

void FMovementCore::EndScript(FActor& actor, EMoveResult result)
{
	if (!actor.scripted)
	{
		return;
	}
	actor.scripted = false;
	actor.script.clear();
	Emit(EMovementEvent::ScriptFinished, actor, actor.cell, actor.cell, result);
}

// Takes the next scripted steps while the actor stands (instant steps run on).
void FMovementCore::StepScript(FActor& actor)
{
	while (actor.scripted && actor.duration == 0 && !mPaused && !ScriptHeldBack(actor))
	{
		if (actor.script.empty())
		{
			EndScript(actor, EMoveResult::Started);
			return;
		}
		const EDirection direction = actor.script.front();
		actor.script.pop_front();
		const EMoveResult result = StepActor(actor, direction);
		if (result != EMoveResult::Started)
		{
			EndScript(actor, result);
		}
	}
}
