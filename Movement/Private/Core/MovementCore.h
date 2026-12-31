#pragma once
// The implementation behind FMovementSystem. The public methods are described in Core/MovementSystem.h.
#include "Core/MovementSystem.h"

#include <deque>
#include <map>
#include <memory>

class FMovementCore
{
public:
	using FListener = FMovementSystem::FListener;

	explicit FMovementCore(FGrid& grid);
	~FMovementCore();
	FMovementCore(const FMovementCore&) = delete;
	FMovementCore& operator=(const FMovementCore&) = delete;

	bool AddActor(const FActorDef& def);
	EMoveResult RequestMove(FThingId id, EDirection direction);
	bool AddObject(const FObjectDef& def);
	bool RemoveObject(FThingId id);
	bool SetObjectBlocking(FThingId id, bool blocking);
	bool GetObjectCell(FThingId id, FCell& cell) const;
	bool SetObjectMovable(FThingId id, bool movable);
	bool SetObjectLocked(FThingId id, bool locked);
	void SetMaxPushChain(int32 objects);
	bool SetInteraction(FThingId id, FInteractionDef interaction);
	bool ClearInteraction(FThingId id);
	FThingId FindInteractable(FThingId actorId) const;
	FInteractionResult Interact(FThingId actorId);
	bool FinishInteraction(FThingId actorId, bool succeeded);
	bool IsInteracting(FThingId actorId) const;
	FMovementSnapshot Save() const;
	bool Load(const FMovementSnapshot& snapshot);
	bool SetInputConfig(const FInputConfig& config);
	const FInputConfig& GetInputConfig() const;
	EMoveResult Press(FThingId id, EDirection direction);
	void Release(FThingId id, EDirection direction);
	void ReleaseAll(FThingId id);
	bool Lock(FThingId id, ELockReason reason);
	bool Unlock(FThingId id, ELockReason reason);
	void LockAll(ELockReason reason);
	bool UnlockAll(ELockReason reason);
	bool IsLocked(FThingId id) const;
	EMoveResult RunScript(FThingId id, const std::vector<EDirection>& steps, bool playerMayInterrupt);
	bool CancelScript(FThingId id);
	bool IsScripted(FThingId id) const;
	bool Face(FThingId id, EDirection direction);
	bool RemoveActor(FThingId id);
	bool Teleport(FThingId id, FCell cell);
	bool SetDurations(FThingId id, double walk, double run);
	bool SetSpeedScale(FThingId id, double scale);
	bool SetRunning(FThingId id, bool running);
	void SetPaused(bool paused);
	bool IsPaused() const;
	bool Advance(double seconds);
	bool GetCell(FThingId id, FCell& cell) const;
	bool GetFacing(FThingId id, EDirection& facing) const;
	bool IsMoving(FThingId id) const;
	bool GetVisualPosition(FThingId id, double& x, double& y) const;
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
	bool IsIdle() const; // nothing that time could change
	FObject* BlockingObjectOn(FCell cell) const;
	int32 PushStrength(const FActor& pusher, FCell object) const;
	EMoveResult CanShift(const FActor& actor, const FObject& object, EDirection direction) const;
	EMoveResult TryPush(const FActor& actor, FCell to, EDirection direction, int64 duration);
	FInteractionResult PushAhead(FActor& actor);
	bool BeginStep(FActor& actor, FCell to, int64 duration); // onto a free cell; false when the grid refuses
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
	int64 StepDuration(const FActor& actor) const;
	void Retime(FActor& actor); // a speed change applies to the step under way, keeping how far it got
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
	// Shared, so calling a listener that may unsubscribe itself copies no function.
	std::map<uint32, std::shared_ptr<const FListener>> mListeners;
	std::vector<uint32> mHandles; // of Dispatch, kept to reuse its memory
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
