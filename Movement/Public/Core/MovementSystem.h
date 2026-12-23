#pragma once
#include "Core/MovementTypes.h"

#include <deque>
#include <functional>
#include <map>
#include <memory>

// Walking on an FGrid. The grid stays the only owner of walkability and occupancy: every actor is one FGridEntity on
// it. A step is committed in the grid when it starts, so two actors can never claim one cell; only the visual position
// lags behind until the step's time has passed (Advance). Not thread safe.
//
// The grid must outlive the system.
class MOVEMENT_API FMovementSystem
{
public:
	using FListener = std::function<void(const FMovementEvent&)>;

	explicit FMovementSystem(FGrid& grid);
	~FMovementSystem();
	FMovementSystem(const FMovementSystem&) = delete;
	FMovementSystem& operator=(const FMovementSystem&) = delete;

	// False for id 0 or a used id, a cell that is outside or blocked, or an unsupported facing.
	bool AddActor(const FActorDef& def);

	// One step. Turns the actor first, so a step refused by the map (Blocked, OutOfBounds) still changes the facing;
	// Busy, Paused, Detached and Unsupported change nothing. A refused step is not queued.
	EMoveResult RequestMove(FThingId id, EDirection direction);
	// Map objects. Ids are shared with actors. A blocking object takes its cell on the grid; a passable one (a rug,
	// a sign on a wall) is only a position. Removing a thing also removes its interaction.
	bool AddObject(const FObjectDef& def);
	bool RemoveObject(FThingId id);
	// Opens and closes a door and the like, keeping its interaction. False when the cell is taken.
	bool SetObjectBlocking(FThingId id, bool blocking);
	bool GetObjectCell(FThingId id, FCell& cell) const;

	// Pushing. An actor that may push and steps into a pushable object moves it one cell on; both are committed
	// together, and the object's cell must be free. Refusals are reported with PushFailed.
	// An object also refuses by its own rules (FObjectDef): locked, direction, floor tag, weight, condition. Heavy
	// objects need helpers: actors standing still beside the object, facing it. With SetMaxPushChain above 1, a row
	// of up to that many pushable objects moves together; if one cannot, none does. A row needs the strength of its
	// heaviest object only, not the sum: the chain limit is what bounds how much one push moves.
	bool SetObjectMovable(FThingId id, bool movable);
	bool SetObjectLocked(FThingId id, bool locked);
	void SetMaxPushChain(int32 objects);

	// Interaction. Any actor or object can get one. The target is looked for in the facing direction, up to the
	// actor's range and not past a wall, then on the actor's own cell; on one cell the highest priority wins, then
	// the lowest id. Every interaction stays open (one per actor and per target) until the client calls
	// FinishInteraction; only one whose handler removed the target finishes by itself.
	bool SetInteraction(FThingId id, FInteractionDef interaction);
	bool ClearInteraction(FThingId id);
	FThingId FindInteractable(FThingId actorId) const; // 0 = nothing
	FInteractionResult Interact(FThingId actorId);
	bool FinishInteraction(FThingId actorId, bool succeeded = true);
	bool IsInteracting(FThingId actorId) const;

	// Save and restore. Load needs every saved id to be added already and the saved cells to be free; otherwise it
	// returns false and changes nothing. Held keys and open interactions are dropped, and no event is sent. Things
	// that are not in the snapshot are left alone.
	FMovementSnapshot Save() const;
	bool Load(const FMovementSnapshot& snapshot);

	// Input. The client sends presses and releases; Advance walks held directions. A front end that cannot see
	// releases uses EInputMode::Tap. Changing to Tap releases everything.
	void SetInputConfig(const FInputConfig& config);
	const FInputConfig& GetInputConfig() const;
	// Steps at once when it can. Held: nothing to do now (already held, or another direction has priority).
	EMoveResult Press(FThingId id, EDirection direction);
	void Release(FThingId id, EDirection direction);
	void ReleaseAll(FThingId id);

	// Restrictions. Locking releases held keys. The All forms also cover actors added later.
	bool Lock(FThingId id, ELockReason reason);
	bool Unlock(FThingId id, ELockReason reason);
	void LockAll(ELockReason reason);
	bool UnlockAll(ELockReason reason);
	bool IsLocked(FThingId id) const;

	// Walks the steps one after another, replacing a running script. The player is refused (Scripted) meanwhile,
	// unless playerMayInterrupt. A blocked step ends the script; ScriptFinished reports how it ended.
	EMoveResult RunScript(FThingId id, const std::vector<EDirection>& steps, bool playerMayInterrupt = false);
	bool CancelScript(FThingId id); // the step under way still finishes
	bool IsScripted(FThingId id) const;

	// Turns without moving. False for an unknown actor or a direction the actor does not support.
	bool Face(FThingId id, EDirection direction);

	// Frees the actor's cell and drops it, also in the middle of a step.
	bool RemoveActor(FThingId id);
	// Puts the actor on a free cell at once, without walking. A step in progress is cancelled.
	bool Teleport(FThingId id, FCell cell);

	// Speed. Changes apply from the next step. The scale multiplies the speed (2 = twice as fast); it must be positive.
	bool SetDurations(FThingId id, double walk, double run);
	bool SetSpeedScale(FThingId id, double scale);
	bool SetRunning(FThingId id, bool running);

	// While paused no time passes and no step starts.
	void SetPaused(bool paused);
	bool IsPaused() const;

	// Moves time forward. Values that are not positive are ignored; one call counts at most an hour.
	void Advance(double seconds);

	bool GetCell(FThingId id, FCell& cell) const;
	bool GetFacing(FThingId id, EDirection& facing) const;
	bool IsMoving(FThingId id) const;
	// Where to draw the actor, in cells: between the two cells during a step.
	bool GetVisualPosition(FThingId id, double& x, double& y) const;

	// Listeners get events in the order they happened, after the state has changed. Returns a handle, never 0.
	uint32 Subscribe(FListener listener);
	void Unsubscribe(uint32 handle);

private:
	struct FActor;
	struct FObject;

	struct FSession
	{
		FThingId target = 0;
		int32 kind = 0;
		bool locked = false;
	};

	bool IsUsed(FThingId id) const;
	FObject* BlockingObjectOn(FCell cell) const;
	int32 PushStrength(const FActor& pusher, FCell object) const;
	EMoveResult CanShift(const FActor& actor, const FObject& object, EDirection direction) const;
	EMoveResult TryPush(const FActor& actor, FCell to, EDirection direction, int64 duration);
	void EmitPush(EMovementEvent type, const FActor& actor, FThingId object, FCell from, FCell to, EMoveResult result);
	FThingId TargetOn(FCell cell, FThingId self, bool sameCell) const;
	bool EndSession(FThingId actorId, bool succeeded);
	void EndSessionsWith(FThingId id);
	void EmitInteraction(EMovementEvent type, const FActor& actor, FThingId target, int32 kind, EMoveResult result);

	FActor* Find(FThingId id);
	const FActor* Find(FThingId id) const;
	bool Turn(FActor& actor, EDirection direction);
	// Ends the step where the grid already has the actor.
	void StopStep(FActor& actor, EMovementEvent event);
	bool OnGrid(const FActor& actor) const;
	EMoveResult StepActor(FActor& actor, EDirection direction); // no checks of input or pause; no Dispatch
	EDirection ActiveDirection(const FActor& actor) const;
	int64 Period(double seconds) const;
	void StepHeld();
	EMoveResult Gate(const FActor& actor, bool playerInput) const;
	bool ScriptHeldBack(const FActor& actor) const;
	void StepScript(FActor& actor);
	void EndScript(FActor& actor, EMoveResult result);
	void Emit(EMovementEvent type, const FActor& actor, FCell from, FCell to,
	          EMoveResult result = EMoveResult::Started);
	void Dispatch();

	FGrid& mGrid;
	std::map<FThingId, std::unique_ptr<FActor>> mActors; // ordered: same result on every run
	std::map<uint32, FListener> mListeners;
	std::deque<FMovementEvent> mEvents;
	std::map<FThingId, std::unique_ptr<FObject>> mObjects;
	std::map<FThingId, FInteractionDef> mInteractions;
	std::map<FThingId, FSession> mSessions; // by the interacting actor
	int32 mMaxPushChain = 1;
	bool mStarting = false; // inside an interaction handler
	uint32 mNextListener = 1;
	bool mDispatching = false;
	bool mPaused = false;
	FInputConfig mInput;
	uint32 mLocks[kLockReasons] = {};
	double mSeconds = 0.0; // total time given to Advance
	int64 mClock = 0; // microseconds already simulated
};
