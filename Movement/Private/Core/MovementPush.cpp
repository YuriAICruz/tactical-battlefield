// Pushing objects. Every check runs before anything moves, so a refused push changes nothing.
#include "Core/MovementInternal.h"

#include <algorithm>

using namespace MovementInternal;

FMovementCore::FObject* FMovementCore::BlockingObjectOn(FCell cell) const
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

bool FMovementCore::SetObjectMovable(FThingId id, bool movable)
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	it->second->def.movable = movable;
	return true;
}

bool FMovementCore::SetObjectLocked(FThingId id, bool locked)
{
	const auto it = mObjects.find(id);
	if (it == mObjects.end())
	{
		return false;
	}
	it->second->def.locked = locked;
	return true;
}

void FMovementCore::SetMaxPushChain(int32 objects)
{
	mMaxPushChain = std::max(objects, 1);
}

// The pusher's strength plus that of every helper: another actor that may push, standing still beside the object
// and facing it, with no lock or script.
int32 FMovementCore::PushStrength(const FActor& pusher, FCell object) const
{
	int32 strength = pusher.def.strength;
	for (const auto& [id, other] : mActors)
	{
		if (other.get() == &pusher || !other->def.canPush || !other->def.canMove || other->duration != 0 ||
			other->scripted || IsLocked(id) || IsDiagonal(other->facing) ||
			other->cell + Offset(other->facing) != object)
		{
			continue;
		}
		strength += other->def.strength;
	}
	return strength;
}

// Why this one object cannot go one cell on. Started = it can, as far as it is concerned.
EMoveResult FMovementCore::CanShift(const FActor& actor, const FObject& object, EDirection direction) const
{
	const FCell next = object.cell + Offset(direction);
	if (!object.def.movable)
	{
		return EMoveResult::Immovable;
	}
	if (object.def.locked)
	{
		return EMoveResult::Locked;
	}
	if (object.duration != 0)
	{
		return EMoveResult::Busy;
	}
	if ((object.def.pushDirections & DirectionBit(direction)) == 0)
	{
		return EMoveResult::NotAllowed;
	}
	if (!mGrid.IsValid(next))
	{
		return EMoveResult::OutOfBounds;
	}
	const std::vector<int32>& tags = object.def.allowedTags;
	if (!tags.empty() && std::find(tags.begin(), tags.end(), mGrid.GetTileTag(next.x, next.y)) == tags.end())
	{
		return EMoveResult::NotAllowed;
	}
	if (object.def.condition && !object.def.condition({actor.def.id, object.def.id, direction, object.cell, next}))
	{
		return EMoveResult::NotAllowed;
	}
	return EMoveResult::Started;
}

// Interact with nothing to interact with: push the object the actor faces, and step after it.
FInteractionResult FMovementCore::PushAhead(FActor& actor)
{
	const FInteractionResult nothing{EInteractResult::NothingFound, 0};
	if (!actor.def.canPush || !actor.def.canMove || IsDiagonal(actor.facing) || !OnGrid(actor))
	{
		return nothing;
	}
	const FCell to = actor.cell + Offset(actor.facing);
	const FObject* object = mGrid.IsValid(to) ? BlockingObjectOn(to) : nullptr;
	if (object == nullptr || !object->def.pushable)
	{
		return nothing;
	}
	const FThingId id = object->def.id;
	const int64 duration = StepDuration(actor);
	const EMoveResult result = TryPush(actor, to, actor.facing, duration);
	if (result == EMoveResult::Started)
	{
		BeginStep(actor, to, duration);
	}
	Dispatch();
	if (result == EMoveResult::Blocked)
	{
		return nothing; // a floor under the object became a wall
	}
	return {result == EMoveResult::Started ? EInteractResult::Pushed : EInteractResult::PushFailed, id};
}

// The actor moves towards `to`, which the grid says is taken. Started: the objects there were pushed and `to` is free.
// Blocked: there is nothing this actor can push (a wall, an actor, a fixed object); no event.
// PushFailed: there is a pushable object, but it cannot move (reported by an event).
EMoveResult FMovementCore::TryPush(const FActor& actor, FCell to, EDirection direction, int64 duration)
{
	// A floor that became impassable under an object still stops the actor, so the object must stay too.
	FObject* first = BlockingObjectOn(to);
	if (first == nullptr || !first->def.pushable || !actor.def.canPush || mGrid.TryGetTile(to)->IsWeightBlocked())
	{
		return EMoveResult::Blocked;
	}

	std::vector<FObject*> chain{first};
	FObject* failed = first;
	int64 weight = first->def.weight;
	EMoveResult reason = CanShift(actor, *first, direction);
	while (reason == EMoveResult::Started)
	{
		const FCell next = chain.back()->cell + Offset(direction);
		if (!mGrid.IsBlocked(next))
		{
			break;
		}
		FObject* following = BlockingObjectOn(next);
		if (following == nullptr || !following->def.pushable || static_cast<int32>(chain.size()) >= mMaxPushChain ||
			mGrid.TryGetTile(next)->IsWeightBlocked())
		{
			reason = EMoveResult::Blocked;
			break;
		}
		chain.push_back(following);
		failed = following;
		weight += following->def.weight;
		reason = CanShift(actor, *following, direction);
	}
	if (reason == EMoveResult::Started && PushStrength(actor, to) < weight)
	{
		failed = first;
		reason = EMoveResult::TooHeavy;
	}

	if (reason != EMoveResult::Started)
	{
		EmitPush(EMovementEvent::PushFailed, actor, failed->def.id, failed->cell, failed->cell + Offset(direction),
		         reason);
		return EMoveResult::PushFailed;
	}

	for (auto it = chain.rbegin(); it != chain.rend(); ++it) // the farthest first, into the free cell
	{
		FObject& object = **it;
		const FCell from = object.cell;
		const FCell next = from + Offset(direction);
		mGrid.MoveUnitToTile(next, &object.entity);
		object.cell = next;
		object.from = duration == 0 ? next : from;
		object.elapsed = 0;
		object.duration = duration;
		object.pushedBy = actor.def.id;
		EmitPush(EMovementEvent::ObjectPushed, actor, object.def.id, from, next, EMoveResult::Started);
		if (duration == 0)
		{
			EmitPush(EMovementEvent::PushFinished, actor, object.def.id, from, next, EMoveResult::Started);
		}
	}
	return EMoveResult::Started;
}

void FMovementCore::EmitPush(EMovementEvent type, const FActor& actor, FThingId object, FCell from, FCell to,
                               EMoveResult result)
{
	const int32 tag = mGrid.IsValid(to) ? mGrid.GetTileTag(to.x, to.y) : 0;
	mEvents.push_back({type, actor.def.id, from, to, actor.facing, result, object, tag});
}
