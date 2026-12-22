// Moving through the graph.
#include "Core/DialogInternal.h"

FDialogSession* FDialogManager::FImpl::Find(FDialogSessionId id)
{
	const auto found = sessions.find(id);
	return found == sessions.end() ? nullptr : &found->second;
}

void FDialogManager::FImpl::Enter(FDialogSession& session, int32 target, int32 jumps)
{
	session.node = target;
	session.speakerGone = false;
	if (target < 0)
	{
		session.state = EDialogState::Finished;
		return;
	}
	const FDialogNode& node = session.Node();
	session.state = node.choices.empty() ? EDialogState::Showing : EDialogState::Choosing;
	LoadText(session);
	if (!node.speakerId.empty() &&
	    (gone.count(node.speakerId) > 0 || (world && !world->IsAvailable(node.speakerId))))
	{
		SpeakerLeft(session, jumps);
		if (session.state != EDialogState::Choosing || session.node != target)
		{
			return; // cancelled or jumped away
		}
	}
	if (session.state == EDialogState::Choosing)
	{
		EnterChoices(session, jumps);
	}
}

// Decides which choices can be picked. With none, the node's fallback is taken.
void FDialogManager::FImpl::EnterChoices(FDialogSession& session, int32 jumps)
{
	const FDialogNode& node = session.Node();
	session.enabled.clear();
	session.selected = -1;
	for (const FDialogChoice& choice : node.choices)
	{
		session.enabled.push_back(PassesAll(session, choice.conditions));
		if (session.enabled.back() && session.selected < 0)
		{
			session.selected = static_cast<int32>(session.enabled.size()) - 1;
		}
	}
	if (session.selected < 0)
	{
		if (!node.fallback.empty() && jumps < 8)
		{
			Enter(session, session.graph->ids.at(node.fallback), jumps + 1);
		}
		else
		{
			Cancel(session);
		}
		return;
	}
	const int32 preferred = node.defaultChoice;
	if (preferred >= 0 && preferred < static_cast<int32>(session.enabled.size()) &&
	    session.enabled[static_cast<size_t>(preferred)])
	{
		session.selected = preferred;
	}
}

void FDialogManager::FImpl::SpeakerLeft(FDialogSession& session, int32 jumps)
{
	const auto found = speakers.find(session.Node().speakerId);
	const EDialogUnavailable policy =
		found == speakers.end() ? EDialogUnavailable::HidePortrait : found->second.onUnavailable;
	if (policy == EDialogUnavailable::HidePortrait)
	{
		session.speakerGone = true;
		return;
	}
	if (policy == EDialogUnavailable::Jump)
	{
		const auto target = session.graph->ids.find(found->second.unavailableNode);
		// Jumps are counted so that two absent speakers cannot send each other round for ever.
		if (target != session.graph->ids.end() && target->second != session.node && jumps < 8)
		{
			Enter(session, target->second, jumps + 1);
			return;
		}
	}
	Cancel(session);
}

void FDialogManager::FImpl::Cancel(FDialogSession& session)
{
	session.state = EDialogState::Cancelled;
	session.node = -1;
}

int32 FDialogManager::FImpl::Following(const FDialogSession& session) const
{
	const FDialogNode& node = session.Node();
	if (node.end)
	{
		return -1;
	}
	if (!node.next.empty())
	{
		return session.graph->ids.at(node.next);
	}
	const int32 count = static_cast<int32>(session.graph->definition.nodes.size());
	return session.node + 1 < count ? session.node + 1 : -1;
}

bool FDialogManager::FImpl::Advance(FDialogSession& session)
{
	if (!session.IsActive() || (IsRevealing(session) && !advanceWhileRevealing))
	{
		return false;
	}
	if (session.page + 1 < PageCount(session))
	{
		++session.page;
		StartPage(session);
		return true;
	}
	if (session.state != EDialogState::Showing)
	{
		return false;
	}
	Enter(session, Following(session));
	return true;
}
