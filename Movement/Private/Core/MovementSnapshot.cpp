// Saving and restoring actors, objects and interactions.
#include "Core/MovementInternal.h"

#include <set>

using namespace MovementInternal;

namespace
{
bool Valid(const FActorDef& def, double speed)
{
	return InRange(def.walkDuration) && InRange(def.runDuration) && InRange(def.walkDuration / speed) &&
		InRange(def.runDuration / speed);
}
}

FMovementSnapshot FMovementCore::Save() const
{
	FMovementSnapshot snapshot;
	snapshot.paused = mPaused;
	std::copy(std::begin(mLocks), std::end(mLocks), snapshot.locks.begin());
	for (const auto& [id, actor] : mActors)
	{
		FActorState state;
		state.def = actor->def;
		state.def.cell = actor->cell;
		state.id = id;
		state.cell = actor->cell;
		state.from = actor->from;
		state.facing = actor->facing;
		state.elapsed = actor->duration == 0 ? 0 : actor->elapsed; // a finished step leaves its time behind
		state.duration = actor->duration;
		state.speed = actor->speed;
		state.running = actor->running;
		std::copy(std::begin(actor->locks), std::end(actor->locks), state.locks.begin());
		const auto session = mSessions.find(id);
		if (session != mSessions.end() && session->second.locked)
		{
			--state.locks[static_cast<size_t>(ELockReason::Interaction)]; // the session itself is not saved
		}
		state.script.assign(actor->script.begin(), actor->script.end());
		state.scripted = actor->scripted;
		state.scriptInterruptible = actor->scriptInterruptible;
		snapshot.actors.push_back(std::move(state));
	}
	for (const auto& [id, object] : mObjects)
	{
		FObjectState state{id, object->cell, object->from, object->duration == 0 ? 0 : object->elapsed,
		                   object->duration, object->def.blocking, object->def.movable, object->def.locked,
		                   object->pushedBy, object->def};
		state.def.cell = object->cell;
		state.def.condition = nullptr;
		snapshot.objects.push_back(std::move(state));
	}
	for (const auto& [id, interaction] : mInteractions)
	{
		FInteractionState state{id, interaction};
		state.def.handler = nullptr;
		snapshot.interactions.push_back(std::move(state));
	}
	return snapshot;
}

bool FMovementCore::Load(const FMovementSnapshot& snapshot)
{
	// Check everything first: a snapshot that does not fit changes nothing.
	std::set<const FGridEntity*> listed; // those already in the system
	std::set<FThingId> ids;
	if (snapshot.version != kSnapshotVersion)
	{
		return false;
	}
	for (const FActorState& state : snapshot.actors)
	{
		const FActorDef& def = state.def;
		if (state.id == 0 || def.id != state.id || !ids.insert(state.id).second || mObjects.contains(state.id) ||
			!Supports(def.eightWayFacing, state.facing) || state.duration < 0 || state.elapsed < 0 ||
			state.elapsed > state.duration || !(state.speed > 0.0) || !std::isfinite(state.speed) ||
			!Valid(def, state.speed) ||
			!std::all_of(state.script.begin(), state.script.end(),
			             [&](EDirection step) { return Supports(def.eightWayFacing, step); }))
		{
			return false;
		}
		if (const FActor* actor = Find(state.id))
		{
			listed.insert(&actor->entity);
		}
	}
	for (const FObjectState& state : snapshot.objects)
	{
		if (state.id == 0 || state.def.id != state.id || !ids.insert(state.id).second || mActors.contains(state.id) ||
			state.duration < 0 || state.elapsed < 0 || state.elapsed > state.duration)
		{
			return false;
		}
		const auto it = mObjects.find(state.id);
		if (it != mObjects.end())
		{
			listed.insert(&it->second->entity);
		}
	}
	for (const FInteractionState& state : snapshot.interactions)
	{
		if (!ids.contains(state.id))
		{
			return false;
		}
	}
	std::set<std::pair<int32, int32>> taken;
	const auto Fits = [&](FCell cell, bool occupies)
	{
		const FGrid::FTileData* tile = mGrid.TryGetTile(cell);
		if (tile == nullptr)
		{
			return false;
		}
		return !occupies || (!tile->IsWeightBlocked() && (tile->unit == nullptr || listed.contains(tile->unit)) &&
			taken.insert({cell.x, cell.y}).second);
	};
	for (const FActorState& state : snapshot.actors)
	{
		if (!Fits(state.cell, true))
		{
			return false;
		}
	}
	for (const FObjectState& state : snapshot.objects)
	{
		if (!Fits(state.cell, state.blocking))
		{
			return false;
		}
	}

	for (const FGridEntity* entity : listed)
	{
		mGrid.ForgetUnit(entity);
	}
	for (const FActorState& state : snapshot.actors)
	{
		if (Find(state.id) == nullptr)
		{
			mActors.emplace(state.id, std::make_unique<FActor>(state.def));
		}
		FActor& actor = *Find(state.id);
		actor.def = state.def;
		mSessions.erase(state.id);
		mGrid.MoveUnitToTile(state.cell, &actor.entity);
		actor.cell = state.cell;
		actor.from = state.duration == 0 ? state.cell : state.from;
		actor.facing = state.facing;
		actor.elapsed = state.elapsed;
		actor.duration = state.duration;
		actor.speed = state.speed;
		actor.running = state.running;
		std::copy(state.locks.begin(), state.locks.end(), std::begin(actor.locks));
		actor.script.assign(state.script.begin(), state.script.end());
		actor.scripted = state.scripted;
		actor.scriptInterruptible = state.scriptInterruptible;
		actor.held.clear(); // no key is down after a load
		actor.queued.reset();
		actor.lastStep = kNever;
		actor.nextStep = 0;
	}
	for (const FObjectState& state : snapshot.objects)
	{
		const auto [it, added] = mObjects.try_emplace(state.id);
		if (added)
		{
			it->second = std::make_unique<FObject>(state.def);
		}
		FObject& object = *it->second;
		auto condition = std::move(object.def.condition); // the client's function stays
		object.def = state.def;
		object.def.condition = std::move(condition);
		object.cell = state.cell;
		object.from = state.duration == 0 ? state.cell : state.from;
		object.elapsed = state.elapsed;
		object.duration = state.duration;
		object.def.blocking = state.blocking;
		object.def.movable = state.movable;
		object.def.locked = state.locked;
		object.pushedBy = state.pushedBy;
		if (state.blocking)
		{
			mGrid.MoveUnitToTile(state.cell, &object.entity);
		}
	}
	// The saved interactions replace those of the listed things; their handlers stay.
	std::map<FThingId, std::function<bool(const FInteractionContext&)>> handlers;
	for (const FThingId id : ids)
	{
		const auto it = mInteractions.find(id);
		if (it != mInteractions.end())
		{
			handlers[id] = std::move(it->second.handler);
			mInteractions.erase(it);
		}
	}
	for (const FInteractionState& state : snapshot.interactions)
	{
		FInteractionDef& interaction = mInteractions[state.id];
		interaction = state.def;
		interaction.handler = std::move(handlers[state.id]);
	}
	mPaused = snapshot.paused;
	std::copy(snapshot.locks.begin(), snapshot.locks.end(), std::begin(mLocks));
	mEvents.clear();
	return true;
}
