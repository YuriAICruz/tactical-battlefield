// Press, release and key repeat.
#include "Core/MovementInternal.h"

using namespace MovementInternal;

namespace
{
// Two steps from input are never closer than this, whatever the configuration says.
constexpr double kShortestRepeat = 0.01;

bool IsVertical(EDirection direction)
{
	return direction == EDirection::Up || direction == EDirection::Down;
}
}

void FMovementSystem::SetInputConfig(const FInputConfig& config)
{
	mInput = config;
	if (config.mode == EInputMode::Tap)
	{
		for (auto& [id, actor] : mActors)
		{
			actor->held.clear();
		}
	}
}

const FInputConfig& FMovementSystem::GetInputConfig() const
{
	return mInput;
}

// The held direction that walks, by the priority policy. The held list is never empty here.
EDirection FMovementSystem::ActiveDirection(const FActor& actor) const
{
	const std::vector<EDirection>& held = actor.held;
	if (mInput.priority == EInputPriority::Oldest)
	{
		return held.front();
	}
	if (mInput.priority == EInputPriority::Vertical || mInput.priority == EInputPriority::Horizontal)
	{
		const bool vertical = mInput.priority == EInputPriority::Vertical;
		for (auto it = held.rbegin(); it != held.rend(); ++it)
		{
			if (IsVertical(*it) == vertical)
			{
				return *it;
			}
		}
	}
	return held.back();
}

int64 FMovementSystem::Period(double seconds) const
{
	return std::max({ToDuration(seconds), ToDuration(mInput.minInterval), ToDuration(kShortestRepeat)});
}

EMoveResult FMovementSystem::Press(FThingId id, EDirection direction)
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
	const bool hold = mInput.mode == EInputMode::Hold;
	const EMoveResult gate = Gate(*actor, true);
	if (gate != EMoveResult::Started)
	{
		return gate; // a locked actor keeps no key, paused or not
	}
	if (mPaused)
	{
		// The key is down: remember it, so it walks once time runs again (unless released first).
		if (hold && std::find(actor->held.begin(), actor->held.end(), direction) == actor->held.end())
		{
			actor->held.push_back(direction);
			actor->nextStep = mClock;
		}
		return EMoveResult::Paused;
	}
	// An interruptible script gives way to the player. A tap that could not step anyway leaves it running.
	const bool wouldDrop = !hold &&
		(mClock - actor->lastStep < ToDuration(mInput.minInterval) ||
		 (actor->duration != 0 && !actor->def.interruptible));
	if (actor->scripted && !wouldDrop)
	{
		EndScript(*actor, EMoveResult::Cancelled);
		Dispatch();
		// A listener may have removed, locked or re-scripted the actor.
		actor = Find(id);
		if (actor == nullptr)
		{
			return EMoveResult::UnknownActor;
		}
		const EMoveResult again = Gate(*actor, true);
		if (again != EMoveResult::Started)
		{
			return again;
		}
	}

	if (hold)
	{
		if (std::find(actor->held.begin(), actor->held.end(), direction) != actor->held.end())
		{
			return EMoveResult::Held; // the system's key repeat: the hold already walks
		}
		actor->held.push_back(direction);
		if (ActiveDirection(*actor) != direction)
		{
			return EMoveResult::Held;
		}
	}

	const bool tooSoon = mClock - actor->lastStep < ToDuration(mInput.minInterval);
	const bool busy = actor->duration != 0 && !actor->def.interruptible;
	if (tooSoon || busy)
	{
		if (hold)
		{
			// Walks as soon as it can.
			actor->nextStep = std::max(mClock, actor->lastStep + ToDuration(mInput.minInterval));
		}
		return busy ? EMoveResult::Busy : EMoveResult::Throttled;
	}

	const EMoveResult result = StepActor(*actor, direction);
	if (hold)
	{
		actor->nextStep = mClock + Period(mInput.initialDelay);
	}
	Dispatch();
	return result;
}

void FMovementSystem::Release(FThingId id, EDirection direction)
{
	if (FActor* actor = Find(id))
	{
		std::erase(actor->held, direction);
	}
}

void FMovementSystem::ReleaseAll(FThingId id)
{
	if (FActor* actor = Find(id))
	{
		actor->held.clear();
	}
}

// Takes every step that a held direction owes at the current time.
void FMovementSystem::StepHeld()
{
	for (auto& [id, actor] : mActors)
	{
		StepScript(*actor);
		if (actor->held.empty() || actor->duration != 0 || actor->nextStep > mClock ||
			Gate(*actor, true) != EMoveResult::Started)
		{
			continue;
		}
		int64 wait = Period(mInput.repeatDelay);
		if (StepActor(*actor, ActiveDirection(*actor)) != EMoveResult::Started)
		{
			// Against a wall: try again no faster than walking, so MoveBlocked does not flood.
			wait = std::max({wait, ToDuration(actor->def.walkDuration), ToDuration(0.1)});
		}
		actor->nextStep = mClock + wait;
	}
	Dispatch();
}
