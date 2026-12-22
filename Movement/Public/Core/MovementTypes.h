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
	Paused,
	Held, // Press only: the direction is held; it walks by the input priority and the repeat timing
	Throttled, // Press only: too soon after the last step
	Immovable, // the actor can never move
	NotControllable, // Press only: not a player's actor
	Locked,
	Scripted, // a script that the player may not interrupt is running
	Cancelled // ScriptFinished only: ended before its last step
};

// Why an actor may not move. Locks are counted: each Lock needs its own Unlock.
enum class ELockReason : uint8
{
	Disabled, // nothing moves it, scripts wait
	Dialog, // blocks input and RequestMove; scripts still walk
	Cutscene, // as Dialog
	Interaction // as Disabled
};
constexpr size_t kLockReasons = 4;

enum class EControl : uint8
{
	Player,
	Npc // moved by RequestMove and scripts, never by Press
};

enum class EInputMode : uint8
{
	Tap, // one step per press; a press during a step is dropped (Busy); Release does nothing
	Hold // a held direction keeps walking; a press that cannot step yet (Busy, Throttled, Paused) still holds
};

// Which held direction walks.
enum class EInputPriority : uint8
{
	Newest,
	Oldest,
	Vertical, // the newest vertical one, else the newest
	Horizontal
};

struct FInputConfig
{
	EInputMode mode = EInputMode::Hold;
	EInputPriority priority = EInputPriority::Newest;
	double initialDelay = 0.25; // from a press to the first repeated step
	double repeatDelay = 0.0; // from the start of one repeated step to the next; a step is never cut short
	double minInterval = 0.05; // no two steps from input are closer than this
};

enum class EMovementEvent : uint8
{
	MoveStarted,
	MoveFinished,
	MoveBlocked,
	FacingChanged,
	MoveCancelled, // a step was cut by a teleport or a removal (an interrupted step reports MoveFinished)
	Teleported,
	ScriptFinished // result: Started = walked to the end, else why it stopped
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
	EControl control = EControl::Player;
	bool canMove = true; // false: never steps or teleports
};
