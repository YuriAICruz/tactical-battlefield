#include "Core/Campaign.h"

namespace
{
	// Clears the dispatching flag even if a callback throws.
	struct FDispatchScope
	{
		explicit FDispatchScope(bool& flag) : mFlag(flag) { mFlag = true; }
		~FDispatchScope() { mFlag = false; }
		bool& mFlag;
	};

	bool IsKnownOutcome(ECampaignOutcome outcome)
	{
		return outcome == ECampaignOutcome::Completed || outcome == ECampaignOutcome::Victory
			|| outcome == ECampaignOutcome::Defeat;
	}

	bool IsAllowedOutcome(ECampaignNodeKind kind, ECampaignOutcome outcome)
	{
		if (!IsKnownOutcome(outcome))
		{
			return false;
		}
		switch (kind)
		{
		case ECampaignNodeKind::Text:
		case ECampaignNodeKind::Conversation:
			return outcome == ECampaignOutcome::Completed;
		case ECampaignNodeKind::Skirmish:
			return outcome != ECampaignOutcome::Completed;
		case ECampaignNodeKind::Custom:
			return true;
		}
		return false;
	}
}

bool FCampaign::AddNode(const FCampaignNode& node)
{
	if (node.id.empty() || mDispatching || mState != ECampaignState::NotStarted || mIndexById.count(node.id) > 0)
	{
		return false;
	}

	mIndexById[node.id] = static_cast<int32>(mNodes.size());
	mNodes.push_back(node);
	return true;
}

bool FCampaign::RoutesValid() const
{
	for (const FCampaignNode& node : mNodes)
	{
		if (!node.onVictory.empty() && mIndexById.count(node.onVictory) == 0)
		{
			return false;
		}
		if (!node.onDefeat.empty() && mIndexById.count(node.onDefeat) == 0)
		{
			return false;
		}
	}
	return true;
}

bool FCampaign::Start()
{
	if (mDispatching || mState != ECampaignState::NotStarted || mNodes.empty() || !RoutesValid())
	{
		return false;
	}

	FDispatchScope scope(mDispatching);
	mState = ECampaignState::InNode;
	mCurrent = 0;
	EnterCurrent();
	DrainQueue();
	return true;
}

bool FCampaign::CompleteNode(ECampaignOutcome outcome)
{
	FStep step;
	step.kind = FStep::EKind::Complete;
	step.outcome = outcome;
	return Run(step);
}

bool FCampaign::GotoNode(const FName& id)
{
	const auto it = mIndexById.find(id);
	if (it == mIndexById.end())
	{
		return false;
	}

	FStep step;
	step.kind = FStep::EKind::Goto;
	step.target = it->second;
	return Run(step);
}

void FCampaign::Reset()
{
	mState = ECampaignState::NotStarted;
	mCurrent = -1;
	mCompleted.clear();
	mAttributes.clear();
	mQueue.clear();
	++mEpoch;
}

const FCampaignNode* FCampaign::GetCurrentNode() const
{
	if (mState != ECampaignState::InNode)
	{
		return nullptr;
	}
	return &mNodes[static_cast<size_t>(mCurrent)];
}

ECampaignState FCampaign::GetState() const
{
	return mState;
}

int32 FCampaign::GetNodeIndex() const
{
	return mState == ECampaignState::InNode ? mCurrent : -1;
}

int32 FCampaign::GetNodeCount() const
{
	return static_cast<int32>(mNodes.size());
}

bool FCampaign::IsNodeCompleted(const FName& id) const
{
	return std::find(mCompleted.begin(), mCompleted.end(), id) != mCompleted.end();
}

void FCampaign::SetAttribute(const FName& key, int32 value)
{
	mAttributes[key] = value;
}

int32 FCampaign::GetAttribute(const FName& key, int32 fallback) const
{
	const auto it = mAttributes.find(key);
	return it != mAttributes.end() ? it->second : fallback;
}

FCampaign::FSnapshot FCampaign::Save() const
{
	FSnapshot snapshot;
	snapshot.state = mState;
	if (mState == ECampaignState::InNode)
	{
		snapshot.currentNode = mNodes[static_cast<size_t>(mCurrent)].id;
	}
	snapshot.completed = mCompleted;
	snapshot.attributes = mAttributes;
	return snapshot;
}

bool FCampaign::Restore(const FSnapshot& snapshot)
{
	if (mDispatching || !RoutesValid())
	{
		return false;
	}

	switch (snapshot.state)
	{
	case ECampaignState::InNode:
		if (snapshot.currentNode.empty() || mIndexById.count(snapshot.currentNode) == 0)
		{
			return false;
		}
		break;
	case ECampaignState::NotStarted:
	case ECampaignState::Finished:
	case ECampaignState::Failed:
		if (!snapshot.currentNode.empty())
		{
			return false;
		}
		break;
	default:
		return false;
	}

	for (const FName& id : snapshot.completed)
	{
		if (mIndexById.count(id) == 0)
		{
			return false;
		}
	}

	// Everything is valid: nothing below can fail.
	mCompleted.clear();
	for (const FName& id : snapshot.completed)
	{
		MarkCompleted(id);
	}
	mAttributes = snapshot.attributes;
	mQueue.clear();
	mState = snapshot.state;
	mCurrent = snapshot.state == ECampaignState::InNode ? mIndexById.at(snapshot.currentNode) : -1;

	if (mState == ECampaignState::InNode)
	{
		FDispatchScope scope(mDispatching);
		EnterCurrent();
		DrainQueue();
	}
	return true;
}

bool FCampaign::CanApply(const FStep& step) const
{
	if (mState != ECampaignState::InNode)
	{
		return false;
	}

	switch (step.kind)
	{
	case FStep::EKind::Complete:
		return IsAllowedOutcome(mNodes[static_cast<size_t>(mCurrent)].kind, step.outcome);
	case FStep::EKind::Goto:
		return step.target >= 0 && step.target < GetNodeCount();
	}
	return false;
}

bool FCampaign::Run(const FStep& step)
{
	if (!CanApply(step))
	{
		return false;
	}

	// Called from inside a callback: run it after the callback returns. It is checked again then,
	// because an earlier queued call may have changed the current node.
	if (mDispatching)
	{
		mQueue.push_back(step);
		return true;
	}

	FDispatchScope scope(mDispatching);
	Apply(step);
	DrainQueue();
	return true;
}

void FCampaign::Apply(const FStep& step)
{
	if (step.kind == FStep::EKind::Goto)
	{
		mCurrent = step.target;
		EnterCurrent();
		return;
	}

	// Copy: the callbacks get this node even though the current node has already moved on.
	const FCampaignNode node = mNodes[static_cast<size_t>(mCurrent)];
	MarkCompleted(node.id);

	// Next-node rule: Defeat -> onDefeat or Failed; otherwise onVictory, then list order, then Finished.
	int32 target = -1;
	ECampaignState endState = ECampaignState::Finished;
	if (step.outcome == ECampaignOutcome::Defeat)
	{
		if (!node.onDefeat.empty())
		{
			target = mIndexById.at(node.onDefeat);
		}
		else
		{
			endState = ECampaignState::Failed;
		}
	}
	else if (!node.onVictory.empty())
	{
		target = mIndexById.at(node.onVictory);
	}
	else if (mCurrent + 1 < GetNodeCount())
	{
		target = mCurrent + 1;
	}

	// State first, then the callbacks.
	if (target >= 0)
	{
		mCurrent = target;
	}
	else
	{
		mState = endState;
		mCurrent = -1;
	}

	const uint32 epoch = mEpoch;
	if (OnNodeCompleted)
	{
		OnNodeCompleted(node, step.outcome);
	}
	if (epoch != mEpoch)
	{
		return; // Reset inside the callback: the rest of this operation no longer applies
	}

	if (target >= 0)
	{
		EnterCurrent();
	}
	else if (endState == ECampaignState::Failed)
	{
		if (OnCampaignFailed)
		{
			OnCampaignFailed(node);
		}
	}
	else if (OnCampaignFinished)
	{
		OnCampaignFinished();
	}
}

void FCampaign::EnterCurrent()
{
	if (OnNodeEntered)
	{
		OnNodeEntered(mNodes[static_cast<size_t>(mCurrent)]);
	}
}

void FCampaign::DrainQueue()
{
	while (!mQueue.empty())
	{
		const FStep step = mQueue.front();
		mQueue.erase(mQueue.begin());
		if (CanApply(step))
		{
			Apply(step);
		}
	}
}

void FCampaign::MarkCompleted(const FName& id)
{
	if (!IsNodeCompleted(id))
	{
		mCompleted.push_back(id);
	}
}
