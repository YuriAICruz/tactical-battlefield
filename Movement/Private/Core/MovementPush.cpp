// Pushing objects. Every check runs before anything moves, so a refused push changes nothing.
#include "Core/MovementInternal.h"

using namespace MovementInternal;

FMovementSystem::FObject* FMovementSystem::BlockingObjectOn(FCell cell) const
{
	for (const auto& [id, object] : mObjects)
	{
		if (object->def.blocking && object->cell == cell)
		{
			return object.get();
		}
	}
	return nullptr;
}

bool FMovementSystem::SetObjectMovable(FThingId id, bool movable)
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	it->second->def.movable = movable;
	return true;
}

// The actor steps into `to`, which the grid says is taken. Started: the object there was pushed and `to` is free.
// Blocked: there is nothing to push. PushFailed: there is, but it cannot move (reported by an event).
EMoveResult FMovementSystem::TryPush(const FActor& actor, FCell to, EDirection direction, int64 duration)
{
	FObject* object = BlockingObjectOn(to);
	// A wall under the object (the map changed) still stops the actor, so the object must stay too.
	if (object == nullptr || !object->def.pushable || !actor.def.canPush || mGrid.TryGetTile(to)->IsWeightBlocked())
	{
		return EMoveResult::Blocked;
	}

	const FCell next = to + Offset(direction);
	EMoveResult reason = EMoveResult::Started;
	if (!object->def.movable)
	{
		reason = EMoveResult::Immovable;
	}
	else if (object->duration != 0)
	{
		reason = EMoveResult::Busy;
	}
	else if (!mGrid.IsValid(next))
	{
		reason = EMoveResult::OutOfBounds;
	}
	else if (mGrid.IsBlocked(next) || !mGrid.MoveUnitToTile(next, &object->entity))
	{
		reason = EMoveResult::Blocked;
	}

	const FThingId id = object->def.id;
	if (reason != EMoveResult::Started)
	{
		EmitPush(EMovementEvent::PushFailed, actor, id, to, next, reason);
		return EMoveResult::PushFailed;
	}
	object->cell = next;
	object->from = duration == 0 ? next : to;
	object->elapsed = 0;
	object->duration = duration;
	object->pushedBy = actor.def.id;
	EmitPush(EMovementEvent::ObjectPushed, actor, id, to, next, EMoveResult::Started);
	if (duration == 0)
	{
		EmitPush(EMovementEvent::PushFinished, actor, id, to, next, EMoveResult::Started);
	}
	return EMoveResult::Started;
}

void FMovementSystem::EmitPush(EMovementEvent type, const FActor& actor, FThingId object, FCell from, FCell to,
                               EMoveResult result)
{
	mEvents.push_back({type, actor.def.id, from, to, actor.facing, result, object, mGrid.GetTileTag(to.x, to.y)});
}
