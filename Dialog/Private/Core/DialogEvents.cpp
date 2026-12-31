// Listeners, and the queue that keeps calls made from callbacks in order.
#include "Core/DialogInternal.h"

namespace
{
// A presenter that changes something every time it is told would never let a call end.
constexpr int32 kMaxPresentRounds = 8;

// Clears the busy flag, and the calls not run yet, even if a port throws.
struct FBusyScope
{
	FBusyScope(bool& flag, std::deque<std::function<bool()>>& queue) : mFlag(flag), mQueue(queue) { mFlag = true; }
	~FBusyScope()
	{
		mFlag = false;
		mQueue.clear();
	}
	bool& mFlag;
	std::deque<std::function<bool()>>& mQueue;
};
}

bool FDialogManager::FImpl::Do(std::function<bool()> call)
{
	if (busy)
	{
		queue.push_back(std::move(call));
		return true;
	}
	FBusyScope scope(busy, queue);
	const bool result = call();
	// The presenter is told once the calls settle; it may ask for more.
	for (int32 round = 0; round < kMaxPresentRounds; ++round)
	{
		while (!queue.empty())
		{
			const std::function<bool()> next = std::move(queue.front());
			queue.pop_front();
			next();
		}
		Present();
		if (queue.empty())
		{
			break;
		}
	}
	return result;
}

void FDialogManager::FImpl::Emit(EDialogEvent type, const FDialogSession& session, const FName& choiceId,
                                 const std::string& message)
{
	FDialogEvent event;
	event.type = type;
	event.session = session.id;
	event.dialogId = session.graph->definition.id;
	event.nodeId = session.node >= 0 ? session.Node().id : FName();
	event.choiceId = choiceId;
	event.message = message;
	// By handle: a listener may subscribe or unsubscribe, and one that was removed must not be called.
	std::vector<uint32> handles;
	for (const auto& [handle, listener] : listeners)
	{
		handles.push_back(handle);
	}
	for (const uint32 handle : handles)
	{
		const auto found = listeners.find(handle);
		if (found == listeners.end())
		{
			continue;
		}
		const FDialogListener listener = found->second; // it may remove itself
		try
		{
			listener(event);
		}
		catch (...)
		{
			// A failing listener may not leave the session half way through a step.
		}
	}
}

uint32 FDialogManager::Subscribe(FDialogListener listener)
{
	if (!listener)
	{
		return 0;
	}
	mImpl->listeners[++mImpl->lastListener] = std::move(listener);
	return mImpl->lastListener;
}

bool FDialogManager::Unsubscribe(uint32 handle)
{
	return mImpl->listeners.erase(handle) > 0;
}
