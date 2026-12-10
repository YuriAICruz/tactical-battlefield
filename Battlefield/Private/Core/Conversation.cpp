#include "Core/Conversation.h"

namespace
{
	// Clears the dispatching flag even if a callback throws.
	struct FDispatchScope
	{
		explicit FDispatchScope(bool& flag) : mFlag(flag) { mFlag = true; }
		~FDispatchScope() { mFlag = false; }
		bool& mFlag;
	};
}

bool FConversation::AddLine(const FConversationLine& line)
{
	if (line.id.empty() || mState != EConversationState::NotStarted || mIndexById.count(line.id) > 0)
	{
		return false;
	}

	mIndexById[line.id] = static_cast<int32>(mLines.size());
	mLines.push_back(line);
	return true;
}

bool FConversation::Start()
{
	if (mState != EConversationState::NotStarted || mLines.empty())
	{
		return false;
	}

	// A bad graph is caught here, before the player sees it. `next` of a choice line is validated too,
	// even though it is not used at runtime.
	for (const FConversationLine& line : mLines)
	{
		if (!line.next.empty() && mIndexById.count(line.next) == 0)
		{
			return false;
		}
		for (const FConversationChoice& choice : line.choices)
		{
			if (!choice.next.empty() && mIndexById.count(choice.next) == 0)
			{
				return false;
			}
		}
	}

	FDispatchScope scope(mDispatching);
	mState = EConversationState::Showing;
	mCurrent = 0;
	ShowCurrent();
	DrainQueue();
	return true;
}

bool FConversation::Advance()
{
	FStep step;
	step.kind = FStep::EKind::Advance;
	return Run(step);
}

bool FConversation::Choose(int32 index)
{
	FStep step;
	step.kind = FStep::EKind::Choose;
	step.index = index;
	return Run(step);
}

bool FConversation::Skip()
{
	FStep step;
	step.kind = FStep::EKind::Skip;
	return Run(step);
}

void FConversation::Reset()
{
	mState = EConversationState::NotStarted;
	mCurrent = -1;
	mResult.clear();
	mQueue.clear();
}

const FConversationLine* FConversation::GetCurrentLine() const
{
	if (mState != EConversationState::Showing)
	{
		return nullptr;
	}
	return &mLines[static_cast<size_t>(mCurrent)];
}

EConversationState FConversation::GetState() const
{
	return mState;
}

int32 FConversation::GetLineCount() const
{
	return static_cast<int32>(mLines.size());
}

const std::map<FName, int32>& FConversation::GetResult() const
{
	return mResult;
}

bool FConversation::CanApply(const FStep& step) const
{
	if (mState != EConversationState::Showing)
	{
		return false;
	}

	const FConversationLine& line = mLines[static_cast<size_t>(mCurrent)];
	switch (step.kind)
	{
	case FStep::EKind::Advance:
		return line.choices.empty();
	case FStep::EKind::Choose:
		return step.index >= 0 && step.index < static_cast<int32>(line.choices.size());
	case FStep::EKind::Skip:
		return true;
	}
	return false;
}

bool FConversation::Run(const FStep& step)
{
	if (!CanApply(step))
	{
		return false;
	}

	// Called from inside a callback: run it after the callback returns. It is checked again then,
	// because an earlier queued call may have changed the current line.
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

void FConversation::Apply(const FStep& step)
{
	const FConversationLine& line = mLines[static_cast<size_t>(mCurrent)];

	int32 target = -1; // -1 = end of the conversation
	switch (step.kind)
	{
	case FStep::EKind::Advance:
		if (!line.next.empty())
		{
			target = mIndexById.at(line.next);
		}
		else if (mCurrent + 1 < GetLineCount())
		{
			target = mCurrent + 1;
		}
		break;

	case FStep::EKind::Choose:
	{
		const FConversationChoice& choice = line.choices[static_cast<size_t>(step.index)];
		if (!choice.attribute.empty())
		{
			mResult[choice.attribute] = choice.value;
		}
		if (!choice.next.empty())
		{
			target = mIndexById.at(choice.next);
		}

		// State first, then the callbacks. The line and choice stay valid: mLines is not modified once started.
		if (target >= 0)
		{
			mCurrent = target;
		}
		else
		{
			mState = EConversationState::Finished;
			mCurrent = -1;
		}
		if (OnChoiceMade)
		{
			OnChoiceMade(line, step.index);
		}
		if (target >= 0)
		{
			if (mState == EConversationState::Showing)
			{
				ShowCurrent();
			}
		}
		else if (OnFinished)
		{
			OnFinished();
		}
		return;
	}

	case FStep::EKind::Skip:
		break;
	}

	if (target >= 0)
	{
		mCurrent = target;
		ShowCurrent();
		return;
	}
	Finish();
}

void FConversation::Finish()
{
	mState = EConversationState::Finished;
	mCurrent = -1;
	if (OnFinished)
	{
		OnFinished();
	}
}

void FConversation::ShowCurrent()
{
	if (OnLineShown)
	{
		OnLineShown(mLines[static_cast<size_t>(mCurrent)]);
	}
}

void FConversation::DrainQueue()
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
