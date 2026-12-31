// Actions of nodes and choices: variables here, the rest to the client, in order, once per session by default.
#include "Core/DialogInternal.h"

#include <limits>

namespace
{
void ApplyVariable(FDialogValue& variable, bool set, const FDialogValue& value)
{
	if (set)
	{
		variable = value;
		return;
	}
	if (variable.isText || value.isText)
	{
		return;
	}
	// Saturates: a counter must not wrap round.
	constexpr int64 high = std::numeric_limits<int64>::max();
	constexpr int64 low = std::numeric_limits<int64>::min();
	const int64 add = value.number;
	variable.number = add > 0 && variable.number > high - add ? high
		                  : add < 0 && variable.number < low - add ? low
		                                                           : variable.number + add;
}
}

// Runs actions[from...]. `owner` names them for the once-only record. False: the session now waits; `resume` holds
// where to go on.
bool FDialogManager::FImpl::RunActions(FDialogSession& session, const std::vector<FDialogAction>& list,
                                       const std::string& owner, size_t from)
{
	for (size_t i = from; i < list.size(); ++i)
	{
		const FDialogAction& action = list[i];
		if (!action.everyVisit && !session.done.insert(owner + "#" + std::to_string(i)).second)
		{
			continue;
		}

		const bool local = action.type == "set_local" || action.type == "add_local";
		if (local || action.type == "set_global" || action.type == "add_global")
		{
			ApplyVariable((local ? session.locals : globals)[action.key],
			              action.type == "set_local" || action.type == "set_global", action.value);
			continue;
		}
		if (!actions)
		{
			continue;
		}
		const uint64 token = action.wait ? ++lastToken : 0;
		if (token != 0)
		{
			// Set before the call, so that the state is right for whatever the client reads.
			session.state = EDialogState::Waiting;
			session.token = token;
			session.resume = i + 1;
		}
		try
		{
			actions->Execute(session.id, action, token);
		}
		catch (...)
		{
			// A failed action that was to be waited for would never be completed.
			const std::string message = "action '" + action.type + "' failed";
			if (token != 0)
			{
				Fail(session, message);
				return false;
			}
			Emit(EDialogEvent::Error, session, {}, message);
		}
		if (token != 0)
		{
			return false;
		}
	}
	return true;
}

bool FDialogManager::Complete(uint64 token)
{
	FImpl* impl = mImpl.get();
	return impl->Do([impl, token] {
		if (token == 0)
		{
			return false;
		}
		for (auto& [id, session] : impl->sessions)
		{
			if ((session.state != EDialogState::Waiting && session.state != EDialogState::Suspended) ||
			    session.token != token)
			{
				continue;
			}
			session.token = 0;
			if (session.state == EDialogState::Suspended)
			{
				session.completed = true; // Resume goes on
			}
			else
			{
				impl->Proceed(session);
			}
			return true;
		}
		return false;
	});
}

void FDialogManager::SetActions(IDialogActions* actions)
{
	mImpl->actions = actions;
}
