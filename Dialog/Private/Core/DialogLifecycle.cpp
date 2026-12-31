// Locks, actors, interaction, moving on without the player, skipping, suspending and resuming.
#include "Core/DialogInternal.h"

void FDialogManager::FImpl::Lock(FDialogSession& session)
{
	if (!locks)
	{
		return;
	}
	const FDialogDefinition& definition = session.graph->definition;
	session.lockOwner = locks;
	if (definition.lockMovement)
	{
		session.locks.push_back(locks->Acquire(session.id, "movement"));
	}
	for (const FName& system : definition.pausedSystems)
	{
		session.locks.push_back(locks->Acquire(session.id, system));
	}
}

// Only this session's own tokens: what others hold stays held.
void FDialogManager::FImpl::Unlock(FDialogSession& session)
{
	const std::vector<uint64> held = std::move(session.locks);
	session.locks.clear();
	for (const uint64 token : held)
	{
		if (session.lockOwner && token != 0)
		{
			session.lockOwner->Release(token);
		}
	}
}

bool FDialogManager::FImpl::ActorBusy(const FName& actorId, FDialogSessionId except) const
{
	if (!exclusive || actorId.empty())
	{
		return false;
	}
	for (const auto& [id, session] : sessions)
	{
		if (id != except && session.actor == actorId && (session.IsRunning() || session.starting))
		{
			return true;
		}
	}
	return false;
}

// Goes on after the action a session was waiting for.
void FDialogManager::FImpl::Proceed(FDialogSession& session)
{
	if (session.choice >= 0)
	{
		FinishChoice(session, session.resume);
	}
	else
	{
		Enter(session, session.node, session.resume);
	}
}

// After a load a question may have nothing left to pick: take the fallback, as on entering the node.
void FDialogManager::FImpl::RescueChoices(FDialogSession& session)
{
	if (session.state != EDialogState::Choosing || session.selected >= 0)
	{
		return;
	}
	const FName& fallback = session.Node().fallback;
	if (fallback.empty())
	{
		Fail(session, "no choice can be picked");
		return;
	}
	Enter(session, session.graph->ids.at(fallback));
}

// Runs through the lines, with their actions, up to a choice, a waiting action or the end.
bool FDialogManager::FImpl::Skip(FDialogSession& session)
{
	if (!session.IsActive() || !session.graph->definition.skippable)
	{
		return false;
	}
	const int32 limit = static_cast<int32>(session.graph->definition.nodes.size()) * 2 + 16;
	for (int32 i = 0; i < limit && session.state == EDialogState::Showing; ++i)
	{
		Emit(EDialogEvent::LineFinished, session);
		Enter(session, Following(session));
	}
	if (session.IsActive())
	{
		session.page = PageCount(session) - 1;
		StartPage(session);
		session.revealed = session.pageLength;
	}
	return true;
}

// Scripted dialogues and lines with a delay move on once their text has been up long enough.
void FDialogManager::FImpl::AutoAdvance(FDialogSession& session, float seconds)
{
	if (!session.IsActive() || IsRevealing(session))
	{
		return;
	}
	const float own = session.Node().autoSeconds;
	if (own < 0.0f && !session.graph->definition.scripted)
	{
		return;
	}
	session.waited += seconds;
	if (session.waited < (own >= 0.0f ? own : autoDelay))
	{
		return;
	}
	session.waited = 0.0;
	if (session.state == EDialogState::Choosing && IsRead(session))
	{
		Choose(session, session.selected);
	}
	else
	{
		Advance(session);
	}
}

void FDialogManager::SetLocks(IDialogLocks* locks) { mImpl->locks = locks; }
void FDialogManager::SetExclusive(bool exclusive) { mImpl->exclusive = exclusive; }
void FDialogManager::SetAutoDelay(float seconds) { mImpl->autoDelay = seconds; }

bool FDialogManager::BindInteraction(const FName& targetId, const FName& dialogId)
{
	if (targetId.empty())
	{
		return false;
	}
	if (dialogId.empty())
	{
		return mImpl->interactions.erase(targetId) > 0;
	}
	mImpl->interactions[targetId] = dialogId;
	return true;
}

FDialogSessionId FDialogManager::Interact(const FName& targetId, const FName& actorId)
{
	const auto found = mImpl->interactions.find(targetId);
	if (found == mImpl->interactions.end() || mImpl->gone.count(targetId) > 0 ||
	    (mImpl->world && !mImpl->world->IsAvailable(targetId)) || mImpl->ActorBusy(actorId, 0))
	{
		return 0;
	}
	const FDialogSessionId session = Create(found->second, actorId);
	if (session != 0 && !Start(session))
	{
		Remove(session);
		return 0;
	}
	FDialogSession* started = mImpl->Find(session);
	if (started && started->state == EDialogState::Created)
	{
		started->starting = true; // queued: the actor is taken already
	}
	return session;
}

bool FDialogManager::Skip(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		return found && impl->Skip(*found);
	});
}

bool FDialogManager::Suspend(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		if (!found || !found->IsRunning())
		{
			return false;
		}
		found->suspendedFrom = found->state;
		found->state = EDialogState::Suspended;
		found->held.clear();
		impl->Unlock(*found);
		return true;
	});
}

bool FDialogManager::Resume(FDialogSessionId session)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session] {
		FDialogSession* found = impl->Find(session);
		if (!found || found->state != EDialogState::Suspended || impl->ActorBusy(found->actor, session))
		{
			return false;
		}
		impl->Lock(*found);
		found->state = found->suspendedFrom;
		if (found->state == EDialogState::Waiting)
		{
			if (found->completed)
			{
				found->completed = false;
				impl->Proceed(*found);
			}
			return true;
		}
		// What changed meanwhile: the language or window size, the text speed, the speaker.
		if (found->textStamp != impl->textStamp)
		{
			impl->LoadText(*found);
			found->revealed = found->pageLength;
		}
		if (impl->SpeedOf(*found) <= 0.0f)
		{
			found->revealed = found->pageLength;
		}
		impl->CheckSpeaker(*found);
		impl->RescueChoices(*found);
		return true;
	});
}
