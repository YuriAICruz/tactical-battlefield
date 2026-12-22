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

	// One step. Turns the actor first, so a blocked step still changes the facing.
	EMoveResult RequestMove(FThingId id, EDirection direction);
	// Turns without moving. False for an unknown actor or a direction the actor does not support.
	bool Face(FThingId id, EDirection direction);

	// Moves time forward. Negative values are ignored.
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

	FActor* Find(FThingId id);
	const FActor* Find(FThingId id) const;
	bool Turn(FActor& actor, EDirection direction);
	void Emit(EMovementEvent type, const FActor& actor, FCell from, FCell to,
	          EMoveResult result = EMoveResult::Started);
	void Dispatch();

	FGrid& mGrid;
	std::map<FThingId, std::unique_ptr<FActor>> mActors; // ordered: same result on every run
	std::map<uint32, FListener> mListeners;
	std::deque<FMovementEvent> mEvents;
	uint32 mNextListener = 1;
	bool mDispatching = false;
	double mSeconds = 0.0; // total time given to Advance
	int64 mClock = 0; // microseconds already simulated
};
