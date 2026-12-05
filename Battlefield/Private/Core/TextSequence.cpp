#include "Core/TextSequence.h"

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

bool FTextSequence::AddPage(const FTextPage& page)
{
	if (page.textId.empty() || mState != ETextSequenceState::NotStarted)
	{
		return false;
	}

	mPages.push_back(page);
	return true;
}

bool FTextSequence::Start()
{
	if (mState != ETextSequenceState::NotStarted || mPages.empty())
	{
		return false;
	}

	FDispatchScope scope(mDispatching);
	mState = ETextSequenceState::Showing;
	mIndex = 0;
	ShowCurrent();
	DrainQueue();
	return true;
}

bool FTextSequence::Advance()
{
	return Run(EStep::Advance);
}

bool FTextSequence::Skip()
{
	return Run(EStep::Skip);
}

void FTextSequence::Reset()
{
	mState = ETextSequenceState::NotStarted;
	mIndex = -1;
	mQueue.clear();
}

const FTextPage* FTextSequence::GetCurrentPage() const
{
	if (mState != ETextSequenceState::Showing)
	{
		return nullptr;
	}
	return &mPages[static_cast<size_t>(mIndex)];
}

ETextSequenceState FTextSequence::GetState() const
{
	return mState;
}

int32 FTextSequence::GetPageIndex() const
{
	return mIndex;
}

int32 FTextSequence::GetPageCount() const
{
	return static_cast<int32>(mPages.size());
}

bool FTextSequence::Run(EStep step)
{
	if (mState != ETextSequenceState::Showing)
	{
		return false;
	}

	// Called from inside a callback: run it after the callback returns.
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

void FTextSequence::Apply(EStep step)
{
	if (step == EStep::Advance && mIndex + 1 < GetPageCount())
	{
		++mIndex;
		ShowCurrent();
		return;
	}

	mState = ETextSequenceState::Finished;
	mIndex = -1;
	if (OnFinished)
	{
		OnFinished();
	}
}

void FTextSequence::ShowCurrent()
{
	if (OnPageShown)
	{
		OnPageShown(mPages[static_cast<size_t>(mIndex)], mIndex);
	}
}

void FTextSequence::DrainQueue()
{
	while (!mQueue.empty())
	{
		const EStep step = mQueue.front();
		mQueue.erase(mQueue.begin());
		if (mState == ETextSequenceState::Showing)
		{
			Apply(step);
		}
	}
}
