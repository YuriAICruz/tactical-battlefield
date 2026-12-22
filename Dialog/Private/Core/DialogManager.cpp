#include "Core/DialogManager.h"

#include <utility>

namespace
{
struct FDialogGraph
{
	FDialogDefinition definition;
	std::map<FName, int32> ids;
};

struct FSession
{
	std::shared_ptr<const FDialogGraph> graph;
	EDialogState state = EDialogState::Created;
	int32 node = -1;
};
}

struct FDialogManager::FImpl
{
	std::map<FName, std::shared_ptr<const FDialogGraph>> dialogs;
	std::map<FDialogSessionId, FSession> sessions;
	FDialogSessionId lastSession = 0;

	FSession* Find(FDialogSessionId id)
	{
		const auto found = sessions.find(id);
		return found == sessions.end() ? nullptr : &found->second;
	}

	static const FDialogNode& NodeOf(const FSession& session)
	{
		return session.graph->definition.nodes[static_cast<size_t>(session.node)];
	}

	// `target` is a node index, or -1 to end the dialogue.
	static void Enter(FSession& session, int32 target)
	{
		session.node = target;
		if (target < 0)
		{
			session.state = EDialogState::Finished;
			return;
		}
		session.state = NodeOf(session).choices.empty() ? EDialogState::Showing : EDialogState::Choosing;
	}

	static int32 IndexOf(const FSession& session, const FName& id)
	{
		return id.empty() ? -1 : session.graph->ids.at(id);
	}

	static int32 Following(const FSession& session)
	{
		const FDialogNode& node = NodeOf(session);
		if (node.end)
		{
			return -1;
		}
		if (!node.next.empty())
		{
			return IndexOf(session, node.next);
		}
		const int32 count = static_cast<int32>(session.graph->definition.nodes.size());
		return session.node + 1 < count ? session.node + 1 : -1;
	}
};

FDialogManager::FDialogManager() : mImpl(std::make_unique<FImpl>()) {}
FDialogManager::~FDialogManager() = default;

FDialogReport FDialogManager::Register(const FDialogDefinition& definition)
{
	FDialogReport report = ValidateDialog(definition);
	if (!report.IsValid())
	{
		return report;
	}
	auto graph = std::make_shared<FDialogGraph>();
	graph->definition = definition;
	for (size_t i = 0; i < definition.nodes.size(); ++i)
	{
		graph->ids[definition.nodes[i].id] = static_cast<int32>(i);
	}
	mImpl->dialogs[definition.id] = std::move(graph);
	return report;
}

bool FDialogManager::HasDialog(const FName& dialogId) const
{
	return mImpl->dialogs.count(dialogId) > 0;
}

FDialogSessionId FDialogManager::Create(const FName& dialogId)
{
	const auto found = mImpl->dialogs.find(dialogId);
	if (found == mImpl->dialogs.end())
	{
		return 0;
	}
	const FDialogSessionId id = ++mImpl->lastSession;
	mImpl->sessions[id].graph = found->second;
	return id;
}

bool FDialogManager::Start(FDialogSessionId session)
{
	FSession* found = mImpl->Find(session);
	if (!found || found->state != EDialogState::Created)
	{
		return false;
	}
	FImpl::Enter(*found, 0);
	return true;
}

bool FDialogManager::Next(FDialogSessionId session)
{
	FSession* found = mImpl->Find(session);
	if (!found || found->state != EDialogState::Showing)
	{
		return false;
	}
	FImpl::Enter(*found, FImpl::Following(*found));
	return true;
}

bool FDialogManager::Choose(FDialogSessionId session, int32 index)
{
	FSession* found = mImpl->Find(session);
	if (!found || found->state != EDialogState::Choosing)
	{
		return false;
	}
	const FDialogNode& node = FImpl::NodeOf(*found);
	if (index < 0 || index >= static_cast<int32>(node.choices.size()))
	{
		return false;
	}
	FImpl::Enter(*found, FImpl::IndexOf(*found, node.choices[static_cast<size_t>(index)].next));
	return true;
}

bool FDialogManager::Remove(FDialogSessionId session)
{
	return mImpl->sessions.erase(session) > 0;
}

EDialogState FDialogManager::GetState(FDialogSessionId session) const
{
	const FSession* found = mImpl->Find(session);
	return found ? found->state : EDialogState::None;
}

const FDialogNode* FDialogManager::GetNode(FDialogSessionId session) const
{
	const FSession* found = mImpl->Find(session);
	if (!found || (found->state != EDialogState::Showing && found->state != EDialogState::Choosing))
	{
		return nullptr;
	}
	return &FImpl::NodeOf(*found);
}
