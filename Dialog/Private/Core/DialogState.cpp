// Conditions: where a value comes from and how it is compared.
#include "Core/DialogInternal.h"

#include <algorithm>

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
}

// A variable that was never set reads as 0, or "" when text is expected. A client value that is unknown fails.
bool FDialogManager::FImpl::Passes(const FDialogSession& session, const FDialogCondition& condition) const
{
	const std::map<FName, FDialogValue>* variables = nullptr;
	if (condition.source == "local")
	{
		variables = &session.locals;
	}
	else if (condition.source == "global")
	{
		variables = &globals;
	}

	FDialogValue actual = condition.value.isText ? FDialogValue::Text("") : FDialogValue::Number(0);
	if (variables)
	{
		const auto found = variables->find(condition.key);
		if (found != variables->end())
		{
			actual = found->second;
		}
	}
	else if (!state || !state->Query(condition.source, condition.key, actual))
	{
		return false;
	}
	return Compare(actual, condition.compare, condition.value);
}

bool FDialogManager::FImpl::PassesAll(const FDialogSession& session,
                                      const std::vector<FDialogCondition>& conditions) const
{
	return std::all_of(conditions.begin(), conditions.end(),
	                   [&](const FDialogCondition& condition) { return Passes(session, condition); });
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
