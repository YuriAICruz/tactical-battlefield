// Values: variables, the game's state, history, conditions, variable actions and {placeholders}.
#include "Core/DialogInternal.h"

#include <algorithm>
#include <limits>

namespace
{
bool Compare(const FDialogValue& actual, EDialogCompare compare, const FDialogValue& expected)
{
	if (compare == EDialogCompare::Equal)
	{
		return actual == expected;
	}
	if (compare == EDialogCompare::NotEqual)
	{
		return !(actual == expected);
	}
	if (actual.isText || expected.isText)
	{
		return false; // only numbers have an order
	}
	switch (compare)
	{
	case EDialogCompare::Less:
		return actual.number < expected.number;
	case EDialogCompare::LessEqual:
		return actual.number <= expected.number;
	case EDialogCompare::Greater:
		return actual.number > expected.number;
	case EDialogCompare::GreaterEqual:
		return actual.number >= expected.number;
	default:
		return false;
	}
}

std::string ToText(const FDialogValue& value)
{
	return value.isText ? value.text : std::to_string(value.number);
}
}

// "local" and "global" are variables, "choice" the history; anything else is asked to the game. False: no value.
bool FDialogManager::FImpl::Lookup(const FDialogSession& session, const FName& source, const FName& key,
                                   FDialogValue& out) const
{
	if (source == "local" || source == "global")
	{
		const std::map<FName, FDialogValue>& variables = source == "local" ? session.locals : globals;
		const auto found = variables.find(key);
		if (found == variables.end())
		{
			return false;
		}
		out = found->second;
		return true;
	}
	if (source == "choice")
	{
		const auto found = chosen.find(key);
		if (found == chosen.end())
		{
			return false;
		}
		out = FDialogValue::Text(found->second);
		return true;
	}
	return state && state->Query(source, key, out);
}

// A variable or choice that was never set reads as 0, or "" when text is expected. An unknown game value fails.
bool FDialogManager::FImpl::Passes(const FDialogSession& session, const FDialogCondition& condition) const
{
	const bool own = condition.source == "local" || condition.source == "global" || condition.source == "choice";
	FDialogValue actual;
	if (!Lookup(session, condition.source, condition.key, actual))
	{
		if (!own)
		{
			return false;
		}
		actual = condition.value.isText ? FDialogValue::Text("") : FDialogValue::Number(0);
	}
	return Compare(actual, condition.compare, condition.value);
}

bool FDialogManager::FImpl::PassesAll(const FDialogSession& session,
                                      const std::vector<FDialogCondition>& conditions) const
{
	return std::all_of(conditions.begin(), conditions.end(),
	                   [&](const FDialogCondition& condition) { return Passes(session, condition); });
}

void FDialogManager::FImpl::RunActions(FDialogSession& session, const std::vector<FDialogAction>& actions)
{
	for (const FDialogAction& action : actions)
	{
		const bool local = action.type == "set_local" || action.type == "add_local";
		const bool global = action.type == "set_global" || action.type == "add_global";
		if (!local && !global)
		{
			continue;
		}
		FDialogValue& variable = (local ? session.locals : globals)[action.key];
		if (action.type == "set_local" || action.type == "set_global")
		{
			variable = action.value;
		}
		else if (!variable.isText && !action.value.isText)
		{
			// Saturates: a counter must not wrap round.
			const int64 add = action.value.number;
			constexpr int64 high = std::numeric_limits<int64>::max();
			constexpr int64 low = std::numeric_limits<int64>::min();
			variable.number = add > 0 && variable.number > high - add ? high
				                  : add < 0 && variable.number < low - add ? low
				                                                           : variable.number + add;
		}
	}
}

// Replaces {name} and {source:key}. "{{" stands for "{". What cannot be resolved stays as written.
std::string FDialogManager::FImpl::Fill(const FDialogSession& session, const std::string& raw) const
{
	std::string out;
	for (size_t i = 0; i < raw.size(); ++i)
	{
		if (raw[i] != '{')
		{
			out += raw[i];
			continue;
		}
		if (i + 1 < raw.size() && raw[i + 1] == '{')
		{
			out += '{';
			++i;
			continue;
		}
		const size_t end = raw.find_first_of("{}", i + 1);
		if (end == std::string::npos || raw[end] == '{')
		{
			out += '{'; // no placeholder starts here
			continue;
		}
		const std::string token = raw.substr(i + 1, end - i - 1);
		const size_t colon = token.find(':');
		FDialogValue value;
		const bool found = colon != std::string::npos
			                   ? Lookup(session, token.substr(0, colon), token.substr(colon + 1), value)
			                   : Lookup(session, "local", token, value) || Lookup(session, "global", token, value) ||
				                   Lookup(session, "text", token, value);
		out += found ? ToText(value) : raw.substr(i, end - i + 1);
		i = end;
	}
	return out;
}

bool FDialogManager::SetGlobal(const FName& name, const FDialogValue& value)
{
	if (name.empty())
	{
		return false;
	}
	mImpl->globals[name] = value;
	return true;
}

bool FDialogManager::SetLocal(FDialogSessionId session, const FName& name, const FDialogValue& value)
{
	FDialogSession* found = mImpl->Find(session);
	if (!found || name.empty())
	{
		return false;
	}
	found->locals[name] = value;
	return true;
}

FDialogValue FDialogManager::GetGlobal(const FName& name) const
{
	const auto found = mImpl->globals.find(name);
	return found == mImpl->globals.end() ? FDialogValue() : found->second;
}

FDialogValue FDialogManager::GetLocal(FDialogSessionId session, const FName& name) const
{
	const FDialogSession* found = mImpl->Find(session);
	if (!found)
	{
		return FDialogValue();
	}
	const auto value = found->locals.find(name);
	return value == found->locals.end() ? FDialogValue() : value->second;
}
