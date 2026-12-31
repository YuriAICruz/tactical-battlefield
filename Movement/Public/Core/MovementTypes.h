#pragma once
#include "Core/Grid.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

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
	Immovable, // the actor can never move; in a PushFailed event, the object is stuck for now
	NotControllable, // Press only: not a player's actor
	Locked,
	Scripted, // a script that the player may not interrupt is running
	Cancelled, // ScriptFinished only: ended before its last step
	// An object is in the way and cannot be pushed. The PushFailed event's result says why: Immovable (stuck for
	// now), Locked, Busy (still sliding), Blocked or OutOfBounds (no room behind it), TooHeavy or NotAllowed.
	PushFailed,
	TooHeavy, // PushFailed events only: not enough strength behind it
	NotAllowed, // PushFailed events only: not that way, not onto that floor, or the object's condition said no
	Queued // Press only, tap mode: pressed during a step; it walks when that step ends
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
	Tap, // one step per press; one press made during a step is kept for after it (Queued); Release does nothing
	Hold // a held direction keeps walking; a press that cannot step yet (Busy, Throttled) still holds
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
	ScriptFinished, // result: Started = walked to the end, else why it stopped
	ObjectPushed, // target = the object, from/to = its cells, kind = the tag of the cell it lands on
	PushFailed, // as ObjectPushed; result says why
	PushFinished, // the object has arrived (a pressure plate reacts here); facing is not set
	InteractionStarted, // from = the actor's cell, to = the target's
	InteractionFinished // result: Started = succeeded, Cancelled = failed or the target is gone
};

struct FMovementEvent
{
	EMovementEvent type = EMovementEvent::MoveStarted;
	FThingId actor = 0;
	FCell from;
	FCell to; // the cell asked for, also when blocked
	EDirection facing = EDirection::Down;
	EMoveResult result = EMoveResult::Started;
	FThingId target = 0; // interaction and push events: the other thing
	int32 kind = 0; // interaction events: FInteractionDef::kind; push events: the tag of the `to` cell
};

constexpr uint8 kAllDirections = 0xFF;

constexpr uint8 DirectionBit(EDirection direction)
{
	return static_cast<uint8>(1u << static_cast<uint8>(direction));
}

struct FPushContext
{
	FThingId actor = 0;
	FThingId object = 0;
	EDirection direction = EDirection::Down;
	FCell from;
	FCell to;
};

struct FObjectDef
{
	FThingId id = 0;
	FCell cell;
	bool blocking = true;
	// Pushing (blocking objects only).
	bool pushable = false; // a thing that is pushed: a crate, a boulder
	bool movable = true; // false: stuck for now
	bool locked = false; // as movable, reported as Locked (a puzzle piece waiting for its key)
	uint8 pushDirections = kAllDirections; // DirectionBit of each way it may be pushed
	int32 weight = 1; // strength needed to push it
	std::vector<int32> allowedTags; // floor tags it may be pushed onto; empty = any
	// A last say on the push, such as a quest flag. It must only look: not change the system or the grid.
	std::function<bool(const FPushContext&)> condition;
};

struct FInteractionContext
{
	FThingId actor = 0;
	FThingId target = 0;
	int32 kind = 0;
	std::string resource;
};

struct FInteractionDef
{
	int32 kind = 0; // client id: npc, sign, door, chest...
	std::string resource; // client id: the dialog, the text, the chest content
	int32 priority = 0;
	bool requiresStationary = false; // the actor cannot move until FinishInteraction
	bool fromSameCell = true; // usable while standing on the target's cell
	// Runs when the interaction starts; false refuses it. It may change the map (open a door), not call Interact.
	std::function<bool(const FInteractionContext&)> handler;
};

enum class EInteractResult : uint8
{
	Started,
	UnknownActor,
	NothingFound,
	Busy, // the actor or the target is already in an interaction
	Moving,
	Locked,
	Paused,
	Failed, // the handler refused
	Pushed, // nothing to interact with, so the object ahead was pushed; target = the object
	PushFailed // as Pushed, but it cannot move; the PushFailed event says why
};

struct FInteractionResult
{
	EInteractResult result = EInteractResult::NothingFound;
	FThingId target = 0;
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
	int32 interactionRange = 1; // cells in the facing direction
	bool canPush = true; // may push pushable objects with Interact
	int32 strength = 1;
};

// Saved state, plain data for the client to write to its save file. Times are in microseconds. The definitions of
// things and interactions are saved too, without their functions (FObjectDef::condition, FInteractionDef::handler):
// those cannot be written to a file. Listeners, the input configuration and the push chain limit are not saved.
struct FActorState
{
	FActorDef def;
	FThingId id = 0;
	FCell cell;
	FCell from; // of a step in progress
	EDirection facing = EDirection::Down;
	int64 elapsed = 0;
	int64 duration = 0; // 0 = standing
	double speed = 1.0;
	bool running = false;
	std::array<uint32, kLockReasons> locks{}; // by reason; without the lock of an open interaction, which is not saved
	std::vector<EDirection> script; // steps still to walk
	bool scripted = false;
	bool scriptInterruptible = false;
};

struct FObjectState
{
	FThingId id = 0;
	FCell cell;
	FCell from; // while being pushed
	int64 elapsed = 0;
	int64 duration = 0; // 0 = at rest
	bool blocking = true;
	bool movable = true;
	bool locked = false;
	FThingId pushedBy = 0;
	FObjectDef def;
};

struct FInteractionState
{
	FThingId id = 0;
	FInteractionDef def;
};

// Raised when the saved fields change; Load refuses any other version.
constexpr int32 kSnapshotVersion = 2;

struct FMovementSnapshot
{
	int32 version = kSnapshotVersion;
	bool paused = false;
	std::array<uint32, kLockReasons> locks{}; // LockAll counts
	std::vector<FActorState> actors;
	std::vector<FObjectState> objects;
	std::vector<FInteractionState> interactions;
};
