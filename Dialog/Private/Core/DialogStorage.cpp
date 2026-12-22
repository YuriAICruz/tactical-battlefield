// Saving sessions as plain data and building them again.
#include "Core/DialogInternal.h"

#include <algorithm>

void FDialogManager::SetSavingEnabled(bool enabled) { mImpl->saving = enabled; }

bool FDialogManager::Save(FDialogSessionId session, FDialogSnapshot& out) const
{
	const FDialogSession* found = mImpl->Find(session);
	// node < 0: not started, over, or only just starting.
	if (!mImpl->saving || !found || found->node < 0 ||
	    (!found->IsRunning() && found->state != EDialogState::Suspended))
	{
		return false;
	}
	const bool suspended = found->state == EDialogState::Suspended;
	const EDialogState state = suspended ? found->suspendedFrom : found->state;

	out = FDialogSnapshot();
	out.dialogId = found->graph->definition.id;
	out.actorId = found->actor;
	out.nodeId = found->Node().id;
	out.suspended = suspended;
	out.waiting = state == EDialogState::Waiting;
	out.page = found->page;
	const int32 revealed = static_cast<int32>(found->revealed);
	out.revealed = revealed >= found->pageLength ? -1 : revealed;
	out.selected = found->selected;
	out.choice = found->choice;
	out.nextAction = static_cast<uint32>(found->resume);
	out.done.assign(found->done.begin(), found->done.end());
	out.locals = found->locals;
	out.history = found->history;
	out.inputEnabled = found->inputEnabled;
	out.textSpeed = found->textSpeed;
	return true;
}

FDialogShared FDialogManager::SaveShared() const
{
	return {mImpl->globals, mImpl->chosen};
}

void FDialogManager::RestoreShared(const FDialogShared& shared)
{
	FImpl* impl = mImpl.get();
	impl->Do([impl, shared] {
		impl->globals = shared.globals;
		impl->chosen = shared.chosen;
		return true;
	});
}

FDialogSessionId FDialogManager::Restore(const FDialogSnapshot& snapshot)
{
	const auto dialog = mImpl->dialogs.find(snapshot.dialogId);
	if (dialog == mImpl->dialogs.end())
	{
		return 0;
	}
	// The data may have changed since the save.
	const auto node = dialog->second->ids.find(snapshot.nodeId);
	if (node == dialog->second->ids.end())
	{
		return 0;
	}
	const FDialogNode& saved = dialog->second->definition.nodes[static_cast<size_t>(node->second)];
	if (snapshot.choice < -1 || snapshot.choice >= static_cast<int32>(saved.choices.size()) ||
	    (snapshot.choice >= 0 && !snapshot.waiting) ||
	    (!snapshot.suspended && mImpl->ActorBusy(snapshot.actorId, 0)))
	{
		return 0;
	}

	const FDialogSessionId id = Create(snapshot.dialogId, snapshot.actorId);
	FDialogSession& session = *mImpl->Find(id);
	session.starting = true;
	const int32 target = node->second;
	FImpl* impl = mImpl.get();
	impl->Do([impl, id, target, snapshot] {
		FDialogSession* found = impl->Find(id);
		if (!found || found->state != EDialogState::Created)
		{
			return false;
		}
		FDialogSession& restored = *found;
		restored.starting = false;
		restored.node = target;
		restored.choice = snapshot.choice;
		restored.resume = snapshot.nextAction;
		restored.done.insert(snapshot.done.begin(), snapshot.done.end());
		restored.locals = snapshot.locals;
		restored.history = snapshot.history;
		restored.inputEnabled = snapshot.inputEnabled;
		restored.textSpeed = snapshot.textSpeed;

		const FDialogNode& current = restored.Node();
		const EDialogState shown = current.choices.empty() ? EDialogState::Showing : EDialogState::Choosing;
		restored.state = snapshot.waiting ? EDialogState::Waiting : shown;
		if (!snapshot.waiting)
		{
			impl->LoadText(restored);
			restored.page = std::clamp(snapshot.page, 0, impl->PageCount(restored) - 1);
			impl->StartPage(restored);
			restored.revealed = snapshot.revealed < 0 || impl->SpeedOf(restored) <= 0.0f
				                    ? restored.pageLength
				                    : std::min(snapshot.revealed, restored.pageLength);
			// Conditions are looked at again: the game may have moved on.
			if (shown == EDialogState::Choosing)
			{
				impl->EnterChoices(restored);
				const int32 selected = snapshot.selected;
				if (selected >= 0 && selected < static_cast<int32>(restored.enabled.size()) &&
				    restored.enabled[static_cast<size_t>(selected)])
				{
					restored.selected = selected;
				}
			}
		}

		if (snapshot.suspended)
		{
			restored.suspendedFrom = restored.state;
			restored.state = EDialogState::Suspended;
			restored.completed = snapshot.waiting; // whatever it waited for did not survive the load
			return true;
		}
		impl->Lock(restored);
		if (snapshot.waiting)
		{
			impl->Proceed(restored);
		}
		else
		{
			impl->CheckSpeaker(restored);
			impl->RescueChoices(restored);
		}
		return true;
	});
	return id;
}
