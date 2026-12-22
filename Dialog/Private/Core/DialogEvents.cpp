// Listeners, and the queue that keeps calls made from callbacks in order.
#include "Core/DialogInternal.h"

namespace
{
// Clears the busy flag even if a callback throws.
struct FBusyScope
{
	explicit FBusyScope(bool& flag) : mFlag(flag) { mFlag = true; }
	~FBusyScope() { mFlag = false; }
	bool& mFlag;
};
}

bool FDialogManager::FImpl::Do(std::function<bool()> call)
{
	if (busy)
	{
		queue.push_back(std::move(call));
		return true;
	}
	FBusyScope scope(busy);
	const bool result = call();
	while (!queue.empty())
	{
		const std::function<bool()> next = std::move(queue.front());
		queue.pop_front();
		next();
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
	// A copy: a listener may subscribe or unsubscribe.
	const std::map<uint32, FDialogListener> current = listeners;
	for (const auto& [handle, listener] : current)
	{
		listener(event);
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
