// Map objects and interaction.
#include "Core/MovementInternal.h"

using namespace MovementInternal;

bool FMovementSystem::AddObject(const FObjectDef& def)
{
	if (def.id == 0 || IsUsed(def.id) || !mGrid.IsValid(def.cell) || (def.blocking && mGrid.IsBlocked(def.cell)))
	{
		return false;
	}
	auto object = std::make_unique<FObject>(def);
	if (def.blocking && !mGrid.MoveUnitToTile(def.cell, &object->entity))
	{
		return false;
	}
	mObjects.emplace(def.id, std::move(object));
	return true;
}

bool FMovementSystem::RemoveObject(FThingId id)
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	EndSessionsWith(id);
	mInteractions.erase(id);
	mGrid.ForgetUnit(&it->second->entity);
	mObjects.erase(it);
	Dispatch();
	return true;
}

bool FMovementSystem::SetObjectBlocking(FThingId id, bool blocking)
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	FObject& object = *it->second;
	if (object.def.blocking == blocking)
	{
		return true;
	}
	if (!blocking)
	{
		mGrid.ForgetUnit(&object.entity);
	}
	else if (mGrid.IsBlocked(object.cell) || !mGrid.MoveUnitToTile(object.cell, &object.entity))
	{
		return false;
	}
	object.def.blocking = blocking;
	return true;
}

bool FMovementSystem::GetObjectCell(FThingId id, FCell& cell) const
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	cell = it->second->cell;
	return true;
}

bool FMovementSystem::IsUsed(FThingId id) const
{
	return mActors.contains(id) || mObjects.contains(id);
}

bool FMovementSystem::SetInteraction(FThingId id, FInteractionDef def)
{
	if (!IsUsed(id))
	{
		return false;
	}
	mInteractions[id] = std::move(def);
	return true;
}

bool FMovementSystem::ClearInteraction(FThingId id)
{
	return mInteractions.erase(id) != 0;
}

// The best target on one cell: highest priority, then lowest id. 0 when there is none.
FThingId FMovementSystem::TargetOn(FCell cell, FThingId self, bool sameCell) const
{
	FThingId best = 0;
	int32 bestPriority = 0;
	for (const auto& [id, interaction] : mInteractions) // ordered by id
	{
		FCell at;
		if (id == self || !(GetCell(id, at) || GetObjectCell(id, at)) || at != cell ||
			(sameCell && !interaction.fromSameCell))
		{
			continue;
		}
		if (best == 0 || interaction.priority > bestPriority)
		{
			best = id;
			bestPriority = interaction.priority;
		}
	}
	return best;
}

// The facing cells, nearest first, then the actor's own cell.
FThingId FMovementSystem::FindInteractable(FThingId actorId) const
{
	const FActor* actor = Find(actorId);
	if (actor == nullptr)
	{
		return 0;
	}
	FCell cell = actor->cell;
	for (int32 distance = 1; distance <= actor->def.interactionRange; ++distance)
	{
		cell += Offset(actor->facing);
		const FGrid::FTileData* tile = mGrid.TryGetTile(cell);
		if (tile == nullptr)
		{
			break;
		}
		if (const FThingId target = TargetOn(cell, actorId, false))
		{
			return target;
		}
		if (tile->IsWeightBlocked())
		{
			break; // no reaching through walls
		}
	}
	return TargetOn(actor->cell, actorId, true);
}

FInteractionResult FMovementSystem::Interact(FThingId actorId)
{
	const FActor* actor = Find(actorId);
	if (actor == nullptr)
	{
		return {EInteractResult::UnknownActor, 0};
	}
	if (mPaused)
	{
		return {EInteractResult::Paused, 0};
	}
	if (mStarting || mSessions.contains(actorId))
	{
		return {EInteractResult::Busy, 0};
	}
	if (IsLocked(actorId) || actor->scripted)
	{
		return {EInteractResult::Locked, 0};
	}
	if (actor->duration != 0)
	{
		return {EInteractResult::Moving, 0};
	}
	const FThingId target = FindInteractable(actorId);
	if (target == 0)
	{
		return {EInteractResult::NothingFound, 0};
	}
	for (const auto& [other, session] : mSessions)
	{
		if (other == target || session.target == target || session.target == actorId)
		{
			return {EInteractResult::Busy, target};
		}
	}

	const FInteractionDef interaction = mInteractions.at(target); // a copy: the handler may remove the target
	if (interaction.handler)
	{
		const FFlag guard(mStarting);
		if (!interaction.handler({actorId, target, interaction.kind, interaction.resource}))
		{
			return {EInteractResult::Failed, target};
		}
	}
	actor = Find(actorId);
	if (actor == nullptr)
	{
		return {EInteractResult::UnknownActor, target};
	}
	// A handler that removed its target (something picked up) leaves nothing to stay open for.
	const bool open = IsUsed(target);
	mSessions[actorId] = {target, interaction.kind, open && interaction.requiresStationary};
	if (open && interaction.requiresStationary)
	{
		Lock(actorId, ELockReason::Interaction);
	}
	EmitInteraction(EMovementEvent::InteractionStarted, *actor, target, interaction.kind, EMoveResult::Started);
	if (!open)
	{
		EndSession(actorId, true);
	}
	Dispatch();
	return {EInteractResult::Started, target};
}

bool FMovementSystem::FinishInteraction(FThingId actorId, bool succeeded)
{
	const bool ended = EndSession(actorId, succeeded);
	Dispatch();
	return ended;
}

bool FMovementSystem::IsInteracting(FThingId actorId) const
{
	return mSessions.contains(actorId);
}

bool FMovementSystem::EndSession(FThingId actorId, bool succeeded)
{
	const auto it = mSessions.find(actorId);
	if (it == mSessions.end())
	{
		return false;
	}
	const FSession session = it->second;
	mSessions.erase(it);
	if (const FActor* actor = Find(actorId))
	{
		if (session.locked)
		{
			Unlock(actorId, ELockReason::Interaction);
		}
		EmitInteraction(EMovementEvent::InteractionFinished, *actor, session.target, session.kind,
		                succeeded ? EMoveResult::Started : EMoveResult::Cancelled);
	}
	return true;
}

// A removed thing ends the sessions it takes part in, as failed.
void FMovementSystem::EndSessionsWith(FThingId id)
{
	std::vector<FThingId> actors;
	for (const auto& [actorId, session] : mSessions)
	{
		if (actorId == id || session.target == id)
		{
			actors.push_back(actorId);
		}
	}
	for (const FThingId actorId : actors)
	{
		EndSession(actorId, false);
	}
}

void FMovementSystem::EmitInteraction(EMovementEvent type, const FActor& actor, FThingId target, int32 kind,
                                      EMoveResult result)
{
	FCell at = actor.cell;
	if (!GetCell(target, at))
	{
		GetObjectCell(target, at);
	}
	mEvents.push_back({type, actor.def.id, actor.cell, at, actor.facing, result, target, kind});
}
