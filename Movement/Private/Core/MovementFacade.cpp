// FMovementSystem: the public face, which only forwards to FMovementCore.
#include "Core/MovementCore.h"

#include <utility>

FMovementSystem::FMovementSystem(FGrid& grid) : mCore(std::make_unique<FMovementCore>(grid))
{
}

FMovementSystem::~FMovementSystem() = default;

bool FMovementSystem::AddActor(const FActorDef& def)
{
	return mCore->AddActor(def);
}

EMoveResult FMovementSystem::RequestMove(FThingId id, EDirection direction)
{
	return mCore->RequestMove(id, direction);
}

bool FMovementSystem::AddObject(const FObjectDef& def)
{
	return mCore->AddObject(def);
}

bool FMovementSystem::RemoveObject(FThingId id)
{
	return mCore->RemoveObject(id);
}

bool FMovementSystem::SetObjectBlocking(FThingId id, bool blocking)
{
	return mCore->SetObjectBlocking(id, blocking);
}

bool FMovementSystem::GetObjectCell(FThingId id, FCell& cell) const
{
	return mCore->GetObjectCell(id, cell);
}

bool FMovementSystem::SetObjectMovable(FThingId id, bool movable)
{
	return mCore->SetObjectMovable(id, movable);
}

bool FMovementSystem::SetObjectLocked(FThingId id, bool locked)
{
	return mCore->SetObjectLocked(id, locked);
}

void FMovementSystem::SetMaxPushChain(int32 objects)
{
	mCore->SetMaxPushChain(objects);
}

bool FMovementSystem::SetInteraction(FThingId id, FInteractionDef interaction)
{
	return mCore->SetInteraction(id, std::move(interaction));
}

bool FMovementSystem::ClearInteraction(FThingId id)
{
	return mCore->ClearInteraction(id);
}

FThingId FMovementSystem::FindInteractable(FThingId actorId) const
{
	return mCore->FindInteractable(actorId);
}

FInteractionResult FMovementSystem::Interact(FThingId actorId)
{
	return mCore->Interact(actorId);
}

bool FMovementSystem::FinishInteraction(FThingId actorId, bool succeeded)
{
	return mCore->FinishInteraction(actorId, succeeded);
}

bool FMovementSystem::IsInteracting(FThingId actorId) const
{
	return mCore->IsInteracting(actorId);
}

FMovementSnapshot FMovementSystem::Save() const
{
	return mCore->Save();
}

bool FMovementSystem::Load(const FMovementSnapshot& snapshot)
{
	return mCore->Load(snapshot);
}

bool FMovementSystem::SetInputConfig(const FInputConfig& config)
{
	return mCore->SetInputConfig(config);
}

const FInputConfig& FMovementSystem::GetInputConfig() const
{
	return mCore->GetInputConfig();
}

EMoveResult FMovementSystem::Press(FThingId id, EDirection direction)
{
	return mCore->Press(id, direction);
}

void FMovementSystem::Release(FThingId id, EDirection direction)
{
	mCore->Release(id, direction);
}

void FMovementSystem::ReleaseAll(FThingId id)
{
	mCore->ReleaseAll(id);
}

bool FMovementSystem::Lock(FThingId id, ELockReason reason)
{
	return mCore->Lock(id, reason);
}

bool FMovementSystem::Unlock(FThingId id, ELockReason reason)
{
	return mCore->Unlock(id, reason);
}

void FMovementSystem::LockAll(ELockReason reason)
{
	mCore->LockAll(reason);
}

bool FMovementSystem::UnlockAll(ELockReason reason)
{
	return mCore->UnlockAll(reason);
}

bool FMovementSystem::IsLocked(FThingId id) const
{
	return mCore->IsLocked(id);
}

EMoveResult FMovementSystem::RunScript(FThingId id, const std::vector<EDirection>& steps, bool playerMayInterrupt)
{
	return mCore->RunScript(id, steps, playerMayInterrupt);
}

bool FMovementSystem::CancelScript(FThingId id)
{
	return mCore->CancelScript(id);
}

bool FMovementSystem::IsScripted(FThingId id) const
{
	return mCore->IsScripted(id);
}

bool FMovementSystem::Face(FThingId id, EDirection direction)
{
	return mCore->Face(id, direction);
}

bool FMovementSystem::RemoveActor(FThingId id)
{
	return mCore->RemoveActor(id);
}

bool FMovementSystem::Teleport(FThingId id, FCell cell)
{
	return mCore->Teleport(id, cell);
}

bool FMovementSystem::SetDurations(FThingId id, double walk, double run)
{
	return mCore->SetDurations(id, walk, run);
}

bool FMovementSystem::SetSpeedScale(FThingId id, double scale)
{
	return mCore->SetSpeedScale(id, scale);
}

bool FMovementSystem::SetRunning(FThingId id, bool running)
{
	return mCore->SetRunning(id, running);
}

void FMovementSystem::SetPaused(bool paused)
{
	mCore->SetPaused(paused);
}

bool FMovementSystem::IsPaused() const
{
	return mCore->IsPaused();
}

bool FMovementSystem::Advance(double seconds)
{
	return mCore->Advance(seconds);
}

bool FMovementSystem::GetCell(FThingId id, FCell& cell) const
{
	return mCore->GetCell(id, cell);
}

bool FMovementSystem::GetFacing(FThingId id, EDirection& facing) const
{
	return mCore->GetFacing(id, facing);
}

bool FMovementSystem::IsMoving(FThingId id) const
{
	return mCore->IsMoving(id);
}

bool FMovementSystem::GetVisualPosition(FThingId id, double& x, double& y) const
{
	return mCore->GetVisualPosition(id, x, y);
}

uint32 FMovementSystem::Subscribe(FListener listener)
{
	return mCore->Subscribe(std::move(listener));
}

void FMovementSystem::Unsubscribe(uint32 handle)
{
	mCore->Unsubscribe(handle);
}
