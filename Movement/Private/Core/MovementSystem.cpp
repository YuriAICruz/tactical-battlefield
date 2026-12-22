#include "Core/MovementSystem.h"
#include "Core/GridEntity.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <utility>

namespace
{
constexpr double kMicros = 1'000'000.0;

bool IsDiagonal(EDirection direction)
{
	return static_cast<uint8>(direction) % 2 != 0;
}

FCell Step(EDirection direction)
{
	constexpr int32 kDx[] = {0, 1, 1, 1, 0, -1, -1, -1};
	constexpr int32 kDy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
	const uint8 index = static_cast<uint8>(direction);
	return FCell(kDx[index], kDy[index]);
}

bool Supports(bool eightWay, EDirection direction)
{
	return static_cast<uint8>(direction) <= static_cast<uint8>(EDirection::UpLeft) &&
		(eightWay || !IsDiagonal(direction));
}

// Longest step, delay or single Advance: keeps the microsecond clock far from overflow.
constexpr double kMaxSeconds = 3600.0;

// 0 for anything that is not a positive number.
int64 ToMicros(double seconds)
{
	return seconds > 0.0 ? std::llround(std::min(seconds, 1.0e12) * kMicros) : 0;
}

int64 ToDuration(double seconds)
{
	return ToMicros(std::min(seconds, kMaxSeconds));
}

// Clears the flag even when a listener throws.
struct FFlag
{
	bool& flag;

	explicit FFlag(bool& value) : flag(value)
	{
		flag = true;
	}

	~FFlag()
	{
		flag = false;
	}
};
}

struct FMovementSystem::FActor
{
	explicit FActor(const FActorDef& def) : def(def), entity(def.id), facing(def.facing)
	{
	}

	FActorDef def;
	FGridEntity entity;
	EDirection facing;
	double speed = 1.0;
	bool running = false;
	FCell cell;
	FCell from;
	int64 elapsed = 0;
	int64 duration = 0; // 0 = standing
};

FMovementSystem::FMovementSystem(FGrid& grid) : mGrid(grid)
{
}

FMovementSystem::~FMovementSystem()
{
	for (auto& [id, actor] : mActors)
	{
		mGrid.ForgetUnit(&actor->entity);
	}
}

bool FMovementSystem::OnGrid(const FActor& actor) const
{
	const FGrid::FTileData* tile = mGrid.TryGetTile(actor.cell);
	return tile != nullptr && tile->unit == &actor.entity;
}

void FMovementSystem::StopStep(FActor& actor, EMovementEvent event)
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

bool FMovementSystem::RemoveActor(FThingId id)
{
	FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return false;
	}
	StopStep(*actor, EMovementEvent::MoveCancelled);
	mGrid.ForgetUnit(&actor->entity);
	mActors.erase(id);
	Dispatch();
	return true;
}

bool FMovementSystem::Teleport(FThingId id, FCell cell)
{
	FActor* actor = Find(id);
	if (actor == nullptr || !mGrid.IsValid(cell) || (cell != actor->cell && mGrid.IsBlocked(cell)))
	{
		return false;
	}
	const FCell from = actor->cell;
	if (!mGrid.MoveUnitToTile(cell, &actor->entity))
	{
		return false;
	}
	StopStep(*actor, EMovementEvent::MoveCancelled); // reports the step it cuts, before the new cell is set
	actor->cell = actor->from = cell;
	Emit(EMovementEvent::Teleported, *actor, from, cell);
	Dispatch();
	return true;
}

bool FMovementSystem::SetDurations(FThingId id, double walk, double run)
{
	FActor* actor = Find(id);
	const bool valid = actor != nullptr && walk >= 0.0 && run >= 0.0; // also refuses NaN
	if (valid)
	{
		actor->def.walkDuration = walk;
		actor->def.runDuration = run;
	}
	return valid;
}

bool FMovementSystem::SetSpeedScale(FThingId id, double scale)
{
	FActor* actor = Find(id);
	const bool valid = actor != nullptr && scale > 0.0 && std::isfinite(scale);
	if (valid)
	{
		actor->speed = scale;
	}
	return valid;
}

bool FMovementSystem::SetRunning(FThingId id, bool running)
{
	FActor* actor = Find(id);
	if (actor != nullptr)
	{
		actor->running = running;
	}
	return actor != nullptr;
}

void FMovementSystem::SetPaused(bool paused)
{
	mPaused = paused;
}

bool FMovementSystem::IsPaused() const
{
	return mPaused;
}

FMovementSystem::FActor* FMovementSystem::Find(FThingId id)
{
	const auto it = mActors.find(id);
	return it == mActors.end() ? nullptr : it->second.get();
}

const FMovementSystem::FActor* FMovementSystem::Find(FThingId id) const
{
	const auto it = mActors.find(id);
	return it == mActors.end() ? nullptr : it->second.get();
}

bool FMovementSystem::AddActor(const FActorDef& def)
{
	if (def.id == 0 || mActors.contains(def.id) || !Supports(def.eightWayFacing, def.facing) ||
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

EMoveResult FMovementSystem::RequestMove(FThingId id, EDirection direction)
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
	if (actor->duration != 0 && !actor->def.interruptible)
	{
		return EMoveResult::Busy;
	}
	if (!OnGrid(*actor))
	{
		return EMoveResult::Detached;
	}
	StopStep(*actor, EMovementEvent::MoveFinished); // interrupted: the actor did arrive on that cell

	Turn(*actor, direction);
	const FCell from = actor->cell;
	const FCell to = from + Step(direction);
	EMoveResult result = EMoveResult::Started;
	if (!mGrid.IsValid(to))
	{
		result = EMoveResult::OutOfBounds;
	}
	else if (mGrid.IsBlocked(to) || !mGrid.MoveUnitToTile(to, &actor->entity))
	{
		result = EMoveResult::Blocked;
	}

	if (result != EMoveResult::Started)
	{
		Emit(EMovementEvent::MoveBlocked, *actor, from, to, result);
	}
	else
	{
		actor->from = from;
		actor->cell = to;
		actor->elapsed = 0;
		actor->duration = ToDuration((actor->running ? actor->def.runDuration : actor->def.walkDuration) / actor->speed);
		Emit(EMovementEvent::MoveStarted, *actor, from, to);
		if (actor->duration == 0)
		{
			actor->from = to;
			Emit(EMovementEvent::MoveFinished, *actor, from, to);
		}
	}
	Dispatch();
	return result;
}

bool FMovementSystem::Turn(FActor& actor, EDirection direction)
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

bool FMovementSystem::Face(FThingId id, EDirection direction)
{
	FActor* actor = Find(id);
	const bool turned = actor != nullptr && Turn(*actor, direction);
	Dispatch();
	return turned;
}

void FMovementSystem::Advance(double seconds)
{
	if (mPaused || !(seconds > 0.0))
	{
		return;
	}
	// The total is rounded, not each call, so many small calls end where one large call ends.
	mSeconds += std::min(seconds, kMaxSeconds);
	const int64 target = ToMicros(mSeconds);
	while (mClock < target)
	{
		int64 slice = target - mClock;
		for (const auto& [id, actor] : mActors)
		{
			if (actor->duration != 0)
			{
				slice = std::min(slice, actor->duration - actor->elapsed);
			}
		}
		mClock += slice;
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
		Dispatch();
	}
}

bool FMovementSystem::GetCell(FThingId id, FCell& cell) const
{
	const FActor* actor = Find(id);
	if (actor != nullptr)
	{
		cell = actor->cell;
	}
	return actor != nullptr;
}

bool FMovementSystem::GetFacing(FThingId id, EDirection& facing) const
{
	const FActor* actor = Find(id);
	if (actor != nullptr)
	{
		facing = actor->facing;
	}
	return actor != nullptr;
}

bool FMovementSystem::IsMoving(FThingId id) const
{
	const FActor* actor = Find(id);
	return actor != nullptr && actor->duration != 0;
}

bool FMovementSystem::GetVisualPosition(FThingId id, double& x, double& y) const
{
	const FActor* actor = Find(id);
	if (actor == nullptr)
	{
		return false;
	}
	const double t = actor->duration == 0
		                 ? 1.0
		                 : static_cast<double>(actor->elapsed) / static_cast<double>(actor->duration);
	x = actor->from.x + (actor->cell.x - actor->from.x) * t;
	y = actor->from.y + (actor->cell.y - actor->from.y) * t;
	return true;
}

uint32 FMovementSystem::Subscribe(FListener listener)
{
	const uint32 handle = mNextListener++;
	mListeners.emplace(handle, std::move(listener));
	return handle;
}

void FMovementSystem::Unsubscribe(uint32 handle)
{
	mListeners.erase(handle);
}

void FMovementSystem::Emit(EMovementEvent type, const FActor& actor, FCell from, FCell to, EMoveResult result)
{
	mEvents.push_back({type, actor.def.id, from, to, actor.facing, result});
}

void FMovementSystem::Dispatch()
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
		std::vector<uint32> handles;
		for (const auto& [handle, listener] : mListeners)
		{
			handles.push_back(handle);
		}
		for (const uint32 handle : handles)
		{
			const auto it = mListeners.find(handle);
			if (it != mListeners.end() && it->second)
			{
				const FListener listener = it->second; // it may unsubscribe itself
				listener(event);
			}
		}
	}
}
