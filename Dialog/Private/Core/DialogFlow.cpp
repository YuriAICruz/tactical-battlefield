// Moving through the graph.
#include "Core/DialogInternal.h"

namespace
{
constexpr int32 kMaxJumps = 8; // fallbacks and absent speakers may not send each other round for ever
}

FDialogSession* FDialogManager::FImpl::Find(FDialogSessionId id)
{
	const auto found = sessions.find(id);
	return found == sessions.end() ? nullptr : &found->second;
}

// Goes to `target` and on through the nodes that need nobody, until a line waits or the dialogue ends. A loop, not
// recursion: a chain of action-only nodes can be long.
void FDialogManager::FImpl::Enter(FDialogSession& session, int32 target)
{
	const int32 limit = static_cast<int32>(session.graph->definition.nodes.size()) * 2 + 16;
	int32 jumps = 0;
	for (int32 steps = 0;; ++steps)
	{
		session.node = target;
		session.speakerGone = false;
		if (target < 0)
		{
			session.state = EDialogState::Finished;
			return;
		}
		if (steps > limit)
		{
			Cancel(session);
			return;
		}

		const FDialogNode& node = session.Node();
		RunActions(session, node.actions);
		if (node.actionOnly && node.choices.empty())
		{
			target = Following(session);
			continue;
		}
		session.state = node.choices.empty() ? EDialogState::Showing : EDialogState::Choosing;
		LoadText(session);

		if (!node.speakerId.empty() &&
		    (gone.count(node.speakerId) > 0 || (world && !world->IsAvailable(node.speakerId))))
		{
			const int32 jump = SpeakerLeft(session);
			if (jump >= 0)
			{
				if (++jumps > kMaxJumps)
				{
					Cancel(session);
					return;
				}
				target = jump;
				continue;
			}
			if (!session.IsActive())
			{
				return;
			}
		}

		if (session.state == EDialogState::Choosing && !EnterChoices(session))
		{
			if (node.fallback.empty() || ++jumps > kMaxJumps)
			{
				Cancel(session);
				return;
			}
			target = session.graph->ids.at(node.fallback);
			continue;
		}
		return;
	}
}

// Decides which choices can be picked. False: none.
bool FDialogManager::FImpl::EnterChoices(FDialogSession& session)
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
	const int32 preferred = node.defaultChoice;
	if (preferred >= 0 && preferred < static_cast<int32>(session.enabled.size()) &&
	    session.enabled[static_cast<size_t>(preferred)])
	{
		session.selected = preferred;
	}
	return session.selected >= 0;
}

// The speaker of the current line is gone. Returns the node to jump to, or -1 when the session stays where it is
// (portrait hidden) or was cancelled.
int32 FDialogManager::FImpl::SpeakerLeft(FDialogSession& session)
{
	const auto found = speakers.find(session.Node().speakerId);
	const EDialogUnavailable policy =
		found == speakers.end() ? EDialogUnavailable::HidePortrait : found->second.onUnavailable;
	if (policy == EDialogUnavailable::HidePortrait)
	{
		session.speakerGone = true;
		return -1;
	}
	if (policy == EDialogUnavailable::Jump)
	{
		const auto target = session.graph->ids.find(found->second.unavailableNode);
		if (target != session.graph->ids.end() && target->second != session.node)
		{
			return target->second;
		}
	}
	Cancel(session);
	return -1;
}

void FDialogManager::FImpl::Cancel(FDialogSession& session)
{
	session.state = EDialogState::Cancelled;
	session.node = -1;
}

// Where the current node leads when no choice is involved.
int32 FDialogManager::FImpl::Following(const FDialogSession& session) const
{
	const FDialogNode& node = session.Node();
	for (const FDialogBranch& branch : node.branches)
	{
		if (PassesAll(session, branch.conditions))
		{
			return branch.next.empty() ? -1 : session.graph->ids.at(branch.next);
		}
	}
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
