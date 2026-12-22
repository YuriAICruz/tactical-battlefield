// Player input (abstract commands, bindings, hold to repeat) and the choice cursor.
#include "Core/DialogInternal.h"

bool FDialogManager::Bind(const FName& action, EDialogCommand command)
{
	if (action.empty())
	{
		return false;
	}
	mImpl->bindings[action] = command;
	mImpl->ForgetHeld();
	return true;
}

void FDialogManager::Unbind(const FName& action)
{
	mImpl->bindings.erase(action);
	mImpl->ForgetHeld();
}

// After a change of bindings the matching release may never come, which would leave a command stuck down.
void FDialogManager::FImpl::ForgetHeld()
{
	for (auto& [id, session] : sessions)
	{
		session.held.clear();
	}
}

bool FDialogManager::PressAction(FDialogSessionId session, const FName& action)
{
	const auto found = mImpl->bindings.find(action);
	return found != mImpl->bindings.end() && Press(session, found->second);
}

bool FDialogManager::ReleaseAction(FDialogSessionId session, const FName& action)
{
	const auto found = mImpl->bindings.find(action);
	return found != mImpl->bindings.end() && Release(session, found->second);
}

bool FDialogManager::Press(FDialogSessionId session, EDialogCommand command)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, command] {
		FDialogSession* found = impl->Find(session);
		// A scripted dialogue plays by itself; only cancelling is heard.
		if (!found || !found->IsActive() || !found->inputEnabled ||
		    (found->graph->definition.scripted && command != EDialogCommand::Cancel))
		{
			return false;
		}
		// A key that is still down was already handled: one press, one step.
		if (!found->held.emplace(command, impl->repeatDelay).second)
		{
			return false;
		}
		return impl->Handle(*found, command);
	});
}

bool FDialogManager::Release(FDialogSessionId session, EDialogCommand command)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, session, command] {
		FDialogSession* found = impl->Find(session);
		return found && found->held.erase(command) > 0;
	});
}

bool FDialogManager::SetInputEnabled(FDialogSessionId session, bool enabled)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found)
	{
		return false;
	}
	found->inputEnabled = enabled;
	found->held.clear();
	return true;
}

void FDialogManager::SetRepeat(float delaySeconds, float intervalSeconds)
{
	mImpl->repeatDelay = delaySeconds;
	mImpl->repeatInterval = intervalSeconds;
}

bool FDialogManager::FImpl::Confirm(FDialogSession& session)
{
	if (!session.IsActive())
	{
		return false;
	}
	if (IsRevealing(session))
	{
		session.revealed = session.pageLength;
		return true;
	}
	if (session.state == EDialogState::Choosing && IsRead(session))
	{
		return Choose(session, session.selected);
	}
	return Advance(session);
}

bool FDialogManager::FImpl::Handle(FDialogSession& session, EDialogCommand command)
{
	switch (command)
	{
	case EDialogCommand::Confirm:
		return Confirm(session);
	case EDialogCommand::Cancel:
		return CancelByPlayer(session);
	case EDialogCommand::Up:
		return MoveCursor(session, -1);
	case EDialogCommand::Down:
		return MoveCursor(session, 1);
	}
	return false;
}

bool FDialogManager::FImpl::CancelByPlayer(FDialogSession& session)
{
	const FDialogDefinition& definition = session.graph->definition;
	if (definition.cancelPolicy == EDialogCancelPolicy::Cancel)
	{
		Cancel(session);
		return true;
	}
	return definition.cancelPolicy == EDialogCancelPolicy::Skip && Skip(session);
}

bool FDialogManager::FImpl::MoveCursor(FDialogSession& session, int32 step)
{
	if (session.state != EDialogState::Choosing || !IsRead(session))
	{
		return false;
	}
	const int32 count = static_cast<int32>(session.enabled.size());
	for (int32 tried = 1; tried < count; ++tried)
	{
		const int32 index = ((session.selected + step * tried) % count + count) % count;
		if (session.enabled[static_cast<size_t>(index)])
		{
			session.selected = index;
			return true;
		}
	}
	return false;
}

bool FDialogManager::FImpl::Choose(FDialogSession& session, int32 index)
{
	if (session.state != EDialogState::Choosing || !IsRead(session) || index < 0 ||
	    index >= static_cast<int32>(session.enabled.size()) || !session.enabled[static_cast<size_t>(index)])
	{
		return false;
	}
	const FDialogChoice& choice = session.Node().choices[static_cast<size_t>(index)];
	if (!choice.id.empty())
	{
		session.history.emplace_back(session.Node().id, choice.id);
		chosen[session.graph->definition.id + "/" + session.Node().id] = choice.id;
	}
	session.choice = index;
	session.resume = 0;
	// Waiting while the choice is handled: nothing else can be picked meanwhile.
	session.state = EDialogState::Waiting;
	Emit(EDialogEvent::LineFinished, session);
	Emit(EDialogEvent::ChoiceMade, session, choice.id);
	FinishChoice(session, 0);
	return true;
}

// Repeats the commands that stay down. At most one repeat per command and tick, so a slow frame cannot skip lines.
void FDialogManager::FImpl::RepeatHeld(FDialogSession& session, float seconds)
{
	if (repeatDelay <= 0.0f || repeatInterval <= 0.0f)
	{
		return;
	}
	std::vector<EDialogCommand> due;
	for (auto& [command, wait] : session.held)
	{
		wait -= seconds;
		if (wait <= 0.0f)
		{
			wait = repeatInterval;
			due.push_back(command);
		}
	}
	for (const EDialogCommand command : due)
	{
		// A held Confirm never answers: a choice needs its own press.
		const bool answers = command == EDialogCommand::Confirm && session.state == EDialogState::Choosing &&
		                     IsRead(session);
		if (session.IsActive() && !answers)
		{
			Handle(session, command);
		}
	}
}
