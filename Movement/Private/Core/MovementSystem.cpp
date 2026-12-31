#include "Core/MovementInternal.h"

#include <utility>

using namespace MovementInternal;

FMovementCore::FMovementCore(FGrid& grid) : mGrid(grid)
{
}

FMovementCore::~FMovementCore()
{
	for (auto& [id, actor] : mActors)
	{
		mGrid.ForgetUnit(&actor->entity);
	}
	for (auto& [id, object] : mObjects)
	{
		mGrid.ForgetUnit(&object->entity);
	}
}

bool FMovementCore::OnGrid(const FActor& actor) const
{
	const FGrid::FTileData* tile = mGrid.TryGetTile(actor.cell);
	return tile != nullptr && tile->unit == &actor.entity;
}

void FMovementCore::StopStep(FActor& actor, EMovementEvent event)
{
	if (actor.duration == 0)
	{
		return;
	}
	const FCell from = actor.from;
	actor.from = actor.cell;
	actor.duration = 0;
	Emit(event, actor, from, actor.cell);
}

bool FMovementCore::RemoveActor(FThingId id)
{
	FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return false;
	}
	StopStep(*actor, EMovementEvent::MoveCancelled);
	EndScript(*actor, EMoveResult::Cancelled);
	EndSessionsWith(id);
	mInteractions.erase(id);
	mGrid.ForgetUnit(&actor->entity);
	mActors.erase(id);
	Dispatch();
	return true;
}

bool FMovementCore::Teleport(FThingId id, FCell cell)
{
	FActor* actor = Find(id);
	if (actor == nullptr || !actor->def.canMove || !mGrid.IsValid(cell) ||
		(cell != actor->cell && mGrid.IsBlocked(cell)))
	{
		return false;
	}
	const FCell from = actor->cell;
	if (!mGrid.MoveUnitToTile(cell, &actor->entity))
	{
		return false;
	}
	StopStep(*actor, EMovementEvent::MoveCancelled); // reports the step it cuts, before the new cell is set
	EndScript(*actor, EMoveResult::Cancelled);
	actor->queued.reset();
	actor->cell = actor->from = cell;
	Emit(EMovementEvent::Teleported, *actor, from, cell);
	Dispatch();
	return true;
}

bool FMovementCore::SetDurations(FThingId id, double walk, double run)
{
	FActor* actor = Find(id);
	const bool valid = actor != nullptr && walk >= 0.0 && run >= 0.0 && // also refuses NaN
		InRange(walk / actor->speed) && InRange(run / actor->speed) && InRange(walk) && InRange(run);
	if (valid)
	{
		actor->def.walkDuration = walk;
		actor->def.runDuration = run;
		Retime(*actor);
	}
	return valid;
}

bool FMovementCore::SetSpeedScale(FThingId id, double scale)
{
	FActor* actor = Find(id);
	const bool valid = actor != nullptr && scale > 0.0 && std::isfinite(scale) &&
		InRange(actor->def.walkDuration / scale) && InRange(actor->def.runDuration / scale);
	if (valid)
	{
		actor->speed = scale;
		Retime(*actor);
	}
	return valid;
}

bool FMovementCore::SetRunning(FThingId id, bool running)
{
	FActor* actor = Find(id);
	if (actor != nullptr)
	{
		actor->running = running;
		Retime(*actor);
	}
	return actor != nullptr;
}

int64 FMovementCore::StepDuration(const FActor& actor) const
{
	return ToDuration((actor.running ? actor.def.runDuration : actor.def.walkDuration) / actor.speed);
}

void FMovementCore::Retime(FActor& actor)
{
	if (actor.duration == 0)
	{
		return;
	}
	const int64 duration = StepDuration(actor);
	const auto Scale = [duration](int64& elapsed, int64& total)
	{
		elapsed = static_cast<int64>(static_cast<double>(elapsed) / static_cast<double>(total) *
		                             static_cast<double>(duration));
		total = duration;
	};
	// What the actor is pushing slides with it.
	for (const auto& [id, object] : mObjects)
	{
		if (object->duration != 0 && object->pushedBy == actor.def.id)
		{
			Scale(object->elapsed, object->duration);
			if (duration == 0)
			{
				mEvents.push_back({EMovementEvent::PushFinished, object->pushedBy, object->from, object->cell,
				                   EDirection::Down, EMoveResult::Started, id,
				                   mGrid.GetTileTag(object->cell.x, object->cell.y)});
				object->from = object->cell;
			}
		}
	}
	if (duration == 0)
	{
		StopStep(actor, EMovementEvent::MoveFinished);
	}
	else
	{
		Scale(actor.elapsed, actor.duration);
	}
	Dispatch();
}

void FMovementCore::SetPaused(bool paused)
{
	mPaused = paused;
	if (paused)
	{
		for (auto& [id, actor] : mActors)
		{
			actor->held.clear(); // the player presses again after the pause
			actor->queued.reset();
		}
	}
}

bool FMovementCore::IsPaused() const
{
	return mPaused;
}

FMovementCore::FActor* FMovementCore::Find(FThingId id)
{
	const auto it = mActors.find(id);
	return it == mActors.end() ? nullptr : it->second.get();
}

const FMovementCore::FActor* FMovementCore::Find(FThingId id) const
{
	const auto it = mActors.find(id);
	return it == mActors.end() ? nullptr : it->second.get();
}

bool FMovementCore::AddActor(const FActorDef& def)
{
	if (def.id == 0 || IsUsed(def.id) ||!Supports(def.eightWayFacing, def.facing) ||
		!IsStepTime(def.walkDuration) || !IsStepTime(def.runDuration) ||
		!mGrid.IsValid(def.cell) || mGrid.IsBlocked(def.cell))
	{
		return false;
	}

	auto actor = std::make_unique<FActor>(def);
	if (!mGrid.MoveUnitToTile(def.cell, &actor->entity))
	{
		return false;
	}
	actor->cell = actor->from = def.cell;
	mActors.emplace(def.id, std::move(actor));
	return true;
}

EMoveResult FMovementCore::RequestMove(FThingId id, EDirection direction)
{
	FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return EMoveResult::UnknownActor;
	}
	if (!Supports(false, direction))
	{
		return EMoveResult::Unsupported;
	}
	if (mPaused)
	{
		return EMoveResult::Paused;
	}
	const EMoveResult gate = Gate(*actor, false);
	if (gate != EMoveResult::Started)
	{
		return gate;
	}
	if (actor->duration != 0 && !actor->def.interruptible)
	{
		return EMoveResult::Busy;
	}
	EndScript(*actor, EMoveResult::Cancelled);
	actor->queued.reset();
	const EMoveResult result = StepActor(*actor, direction);
	Dispatch();
	return result;
}

EMoveResult FMovementCore::StepActor(FActor& stepping, EDirection direction)
{
	FActor* actor = &stepping;
	if (!OnGrid(*actor))
	{
		return EMoveResult::Detached;
	}
	StopStep(*actor, EMovementEvent::MoveFinished); // interrupted: the actor did arrive on that cell

	Turn(*actor, direction);
	const FCell from = actor->cell;
	const FCell to = from + Offset(direction);
	EMoveResult result = EMoveResult::Started;
	if (!mGrid.IsValid(to))
	{
		result = EMoveResult::OutOfBounds;
	}
	else if (mGrid.IsBlocked(to) || !BeginStep(*actor, to, StepDuration(*actor)))
	{
		result = EMoveResult::Blocked;
	}
	if (result != EMoveResult::Started)
	{
		Emit(EMovementEvent::MoveBlocked, *actor, from, to, result);
	}
	return result;
}

bool FMovementCore::BeginStep(FActor& actor, FCell to, int64 duration)
{
	const FCell from = actor.cell;
	if (!mGrid.MoveUnitToTile(to, &actor.entity))
	{
		return false;
	}
	actor.from = from;
	actor.cell = to;
	actor.elapsed = 0;
	actor.lastStep = mClock;
	actor.duration = duration;
	Emit(EMovementEvent::MoveStarted, actor, from, to);
	if (duration == 0)
	{
		actor.from = to;
		Emit(EMovementEvent::MoveFinished, actor, from, to);
	}
	return true;
}

bool FMovementCore::Turn(FActor& actor, EDirection direction)
{
	if (!Supports(actor.def.eightWayFacing, direction))
	{
		return false;
	}
	if (actor.facing != direction)
	{
		actor.facing = direction;
		Emit(EMovementEvent::FacingChanged, actor, actor.cell, actor.cell);
	}
	return true;
}

bool FMovementCore::Face(FThingId id, EDirection direction)
{
	FActor* actor = Find(id);
	const bool turned = actor != nullptr && Turn(*actor, direction);
	Dispatch();
	return turned;
}

bool FMovementCore::Advance(double seconds)
{
	if (!(seconds >= 0.0) || !InRange(seconds))
	{
		return false;
	}
	if (mPaused || seconds == 0.0)
	{
		return true;
	}
	// The total is rounded, not each call, so many small calls end where one large call ends.
	mSeconds += seconds;
	const int64 target = ToMicros(mSeconds);
	if (IsIdle())
	{
		mClock = target; // nothing to walk: skip the steps through time
		return true;
	}
	StepHeld();
	while (mClock < target)
	{
		int64 slice = target - mClock;
		for (const auto& [id, actor] : mActors)
		{
			if (actor->duration != 0)
			{
				slice = std::min(slice, actor->duration - actor->elapsed);
			}
			else if (!actor->held.empty() && actor->nextStep > mClock)
			{
				slice = std::min(slice, actor->nextStep - mClock);
			}
			else if (actor->queued && actor->lastStep + ToDuration(mInput.minInterval) > mClock)
			{
				slice = std::min(slice, actor->lastStep + ToDuration(mInput.minInterval) - mClock);
			}
		}
		for (const auto& [id, object] : mObjects)
		{
			if (object->duration != 0)
			{
				slice = std::min(slice, object->duration - object->elapsed);
			}
		}
		mClock += slice;
		for (const auto& [id, object] : mObjects)
		{
			if (object->duration != 0 && (object->elapsed += slice) >= object->duration)
			{
				mEvents.push_back({EMovementEvent::PushFinished, object->pushedBy, object->from, object->cell,
				                   EDirection::Down, EMoveResult::Started, id,
				                   mGrid.GetTileTag(object->cell.x, object->cell.y)});
				object->from = object->cell;
				object->duration = 0;
			}
		}
		for (const auto& [id, actor] : mActors)
		{
			if (actor->duration == 0)
			{
				continue;
			}
			actor->elapsed += slice;
			if (actor->elapsed >= actor->duration)
			{
				const FCell from = actor->from;
				actor->from = actor->cell;
				actor->duration = 0;
				Emit(EMovementEvent::MoveFinished, *actor, from, actor->cell);
			}
		}
		Dispatch(); // before the next held step, so a listener can still stop it
		StepHeld();
	}
	return true;
}

bool FMovementCore::IsIdle() const
{
	return std::all_of(mActors.begin(), mActors.end(), [](const auto& entry)
		{
			const FActor& actor = *entry.second;
			return actor.duration == 0 && actor.held.empty() && !actor.queued && !actor.scripted;
		}) &&
		std::all_of(mObjects.begin(), mObjects.end(), [](const auto& entry) { return entry.second->duration == 0; });
}

bool FMovementCore::GetCell(FThingId id, FCell& cell) const
{
	const FActor* actor = Find(id);
	if (actor != nullptr)
	{
		cell = actor->cell;
	}
	return actor != nullptr;
}

bool FMovementCore::GetFacing(FThingId id, EDirection& facing) const
{
	const FActor* actor = Find(id);
	if (actor != nullptr)
	{
		facing = actor->facing;
	}
	return actor != nullptr;
}

bool FMovementCore::IsMoving(FThingId id) const
{
	const FActor* actor = Find(id);
	return actor != nullptr && actor->duration != 0;
}

bool FMovementCore::GetVisualPosition(FThingId id, double& x, double& y) const
{
	const auto Between = [&x, &y](FCell from, FCell to, int64 elapsed, int64 duration)
	{
		const double t = duration == 0 ? 1.0 : static_cast<double>(elapsed) / static_cast<double>(duration);
		x = from.x + (to.x - from.x) * t;
		y = from.y + (to.y - from.y) * t;
		return true;
	};
	if (const FActor* actor = Find(id))
	{
		return Between(actor->from, actor->cell, actor->elapsed, actor->duration);
	}
	const auto it = mObjects.find(id);
	return it != mObjects.end() &&
		Between(it->second->duration == 0 ? it->second->cell : it->second->from, it->second->cell,
		        it->second->elapsed, it->second->duration);
}

uint32 FMovementCore::Subscribe(FListener listener)
{
	const uint32 handle = mNextListener++;
	mListeners.emplace(handle, std::make_shared<const FListener>(std::move(listener)));
	return handle;
}

void FMovementCore::Unsubscribe(uint32 handle)
{
	mListeners.erase(handle);
}

void FMovementCore::Emit(EMovementEvent type, const FActor& actor, FCell from, FCell to, EMoveResult result)
{
	mEvents.push_back({type, actor.def.id, from, to, actor.facing, result});
}

void FMovementCore::Dispatch()
{
	// A listener may call back into the system: its events join the queue and this loop delivers them.
	if (mDispatching)
	{
		return;
	}
	const FFlag guard(mDispatching);
	while (!mEvents.empty())
	{
		const FMovementEvent event = mEvents.front();
		mEvents.pop_front();
		mHandles.clear();
		for (const auto& [handle, listener] : mListeners)
		{
			mHandles.push_back(handle);
		}
		for (const uint32 handle : mHandles) // only this loop changes mHandles: Dispatch does not re-enter
		{
			const auto it = mListeners.find(handle);
			if (it != mListeners.end() && *it->second)
			{
				const std::shared_ptr<const FListener> listener = it->second; // it may unsubscribe itself
				(*listener)(event);
			}
		}
	}
}
