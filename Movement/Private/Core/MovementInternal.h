#pragma once
// Shared by the translation units of FMovementCore.
#include "Core/GridEntity.h"
#include "Core/MovementCore.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <optional>
#include <vector>

namespace MovementInternal
{
constexpr double kMicros = 1'000'000.0;
// Longest step, delay or single Advance: keeps the microsecond clock far from overflow.
constexpr double kMaxSeconds = 3600.0;
// "Has never stepped".
constexpr int64 kNever = -(int64{1} << 60);

// 0 for anything that is not a positive number.
inline int64 ToMicros(double seconds)
{
	return seconds > 0.0 ? std::llround(std::min(seconds, 1.0e12) * kMicros) : 0;
}

inline int64 ToDuration(double seconds)
{
	return ToMicros(std::min(seconds, kMaxSeconds));
}

// A time the client may set. False for NaN too.
inline bool InRange(double seconds)
{
	return seconds <= kMaxSeconds;
}

// A walk or run time. False for a negative one and for NaN.
inline bool IsStepTime(double seconds)
{
	return seconds >= 0.0 && InRange(seconds);
}

inline bool IsDiagonal(EDirection direction)
{
	return static_cast<uint8>(direction) % 2 != 0;
}

inline FCell Offset(EDirection direction)
{
	constexpr int32 kDx[] = {0, 1, 1, 1, 0, -1, -1, -1};
	constexpr int32 kDy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
	const uint8 index = static_cast<uint8>(direction);
	return FCell(kDx[index], kDy[index]);
}

inline bool Supports(bool eightWay, EDirection direction)
{
	return static_cast<uint8>(direction) <= static_cast<uint8>(EDirection::UpLeft) &&
		(eightWay || !IsDiagonal(direction));
}

// Clears the flag even when a callback throws.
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

struct FMovementCore::FObject
{
	explicit FObject(const FObjectDef& def) : def(def), entity(def.id), cell(def.cell)
	{
	}

	FObjectDef def;
	FGridEntity entity; // on the grid only when def.blocking
	FCell cell;
	FCell from; // while pushed
	int64 elapsed = 0;
	int64 duration = 0; // 0 = at rest
	FThingId pushedBy = 0;
};

struct FMovementCore::FActor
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

	// Input.
	std::vector<EDirection> held; // in the order pressed
	std::optional<EDirection> queued; // one tap made during a step
	int64 lastStep = MovementInternal::kNever;
	int64 nextStep = 0; // when a held direction steps again

	// Restrictions.
	uint32 locks[kLockReasons] = {};
	std::deque<EDirection> script;
	bool scripted = false;
	bool scriptInterruptible = false;
};
