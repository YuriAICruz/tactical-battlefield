#pragma once
#include "Core/Grid.h"

#if defined(MOVEMENT_STATIC)
#define MOVEMENT_API
#elif defined(_WIN32)
#if defined(MOVEMENT_EXPORTS)
#define MOVEMENT_API __declspec(dllexport)
#else
#define MOVEMENT_API __declspec(dllimport)
#endif
#else
#define MOVEMENT_API __attribute__((visibility("default")))
#endif

// Id of an actor or an object. Chosen by the client; unique across both, never 0.
using FThingId = uint32;
using FCell = FGrid::FGridCoordinate;

// Clockwise from Up. Up is y - 1. The odd values are the diagonals.
enum class EDirection : uint8
{
	Up,
	UpRight,
	Right,
	DownRight,
	Down,
	DownLeft,
	Left,
	UpLeft
};

enum class EMoveResult : uint8
{
	Started,
	UnknownActor,
	Unsupported, // diagonal steps, or a value that is no direction
	Busy, // already moving
	OutOfBounds,
	Blocked,
	Detached, // the client moved or removed the actor's unit on the grid itself
	Paused
};

enum class EMovementEvent : uint8
{
	MoveStarted,
	MoveFinished,
	MoveBlocked,
	FacingChanged,
	MoveCancelled, // a step was cut by a teleport or a removal (an interrupted step reports MoveFinished)
	Teleported
};

struct FMovementEvent
{
	EMovementEvent type = EMovementEvent::MoveStarted;
	FThingId actor = 0;
	FCell from;
	FCell to; // the cell asked for, also when blocked
	EDirection facing = EDirection::Down;
	EMoveResult result = EMoveResult::Started;
};

struct FActorDef
{
	FThingId id = 0;
	FCell cell;
	EDirection facing = EDirection::Down;
	bool eightWayFacing = false; // facing only: steps are always 4-way
	double walkDuration = 0.15; // seconds per step; 0 = instant
	double runDuration = 0.08;
	bool interruptible = false; // a new step may cut the current one short
};
