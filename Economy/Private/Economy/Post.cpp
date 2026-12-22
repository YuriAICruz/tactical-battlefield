// The one path every movement takes: replay check, validation, application and the ledger record.

#include "Economy/Economy.h"

#include <algorithm>
#include <limits>

#include "Economy/Util.h"

std::optional<FEconomyResult> FEconomy::ReplayLocked(const std::string& requestKey, uint64_t requestHash) const
{
	if (requestKey.empty())
	{
		return std::nullopt;
	}
	const auto used = mRequests.find(requestKey);
	if (used == mRequests.end())
	{
		return std::nullopt;
	}
	const FTransaction& first = mState.ledger[static_cast<size_t>(used->second - 1)];
	if (first.requestHash != requestHash)
	{
		return FEconomyResult{EEconomyError::DuplicateRequest};
	}
	return FEconomyResult{EEconomyError::None, first.id, true};
}

EEconomyError FEconomy::CheckLocked(ETransactionType type, const std::vector<FPosting>& postings,
	FChanges& changes) const
{
	// A move stays inside one account and a correction is above the account's controls.
	const bool controlled = type != ETransactionType::Move && type != ETransactionType::Adjust;
	FChanges totals; // (account, resource)
	// One request may touch a balance more than once: the bounds apply to the net change.
	for (const FPosting& posting : postings)
	{
		const auto resource = mState.resources.find(posting.resource);
		if (resource == mState.resources.end())
		{
			return EEconomyError::UnknownResource;
		}
		if (resource->second.retired)
		{
			return EEconomyError::ResourceRetired;
		}
		if (!resource->second.enabled)
		{
			return EEconomyError::ResourceDisabled;
		}
		if (controlled && !EconomyUtil::IsSystemId(posting.account))
		{
			const EFreeze freeze = mState.accounts.at(posting.account).freeze;
			if (freeze == EFreeze::Both || (freeze == EFreeze::Outgoing && posting.amount < 0) ||
				(freeze == EFreeze::Incoming && posting.amount > 0))
			{
				return EEconomyError::Frozen;
			}
		}
		int64_t& change = changes[{posting.storage, posting.resource}];
		int64_t& total = totals[{posting.account, posting.resource}];
		if (!EconomyUtil::AddChecked(change, posting.amount, change) ||
			!EconomyUtil::AddChecked(total, posting.amount, total))
		{
			return EEconomyError::Overflow;
		}
	}
	for (const auto& [key, change] : changes)
	{
		int64_t after = 0;
		if (!EconomyUtil::AddChecked(StorageBalanceLocked(key.first, key.second), change, after))
		{
			return EEconomyError::Overflow;
		}
		// One storage cannot owe what the others hold, unless the resource may be negative at all.
		if (!EconomyUtil::IsSystemId(key.first) && change < 0 &&
			after < std::min<int64_t>(0, mState.resources.at(key.second).minBalance))
		{
			return EEconomyError::BelowMinimum;
		}
	}
	for (const auto& [key, change] : totals)
	{
		if (EconomyUtil::IsSystemId(key.first))
		{
			continue; // system accounts have no bounds
		}
		int64_t after = 0;
		if (!EconomyUtil::AddChecked(AccountBalanceLocked(key.first, key.second), change, after))
		{
			return EEconomyError::Overflow;
		}
		// A bound only stops a change that moves towards it: a balance that starts outside can still come back.
		const FResourceDef& definition = mState.resources.at(key.second);
		if (change < 0 && after < definition.minBalance)
		{
			return EEconomyError::BelowMinimum;
		}
		if (change > 0 && after > definition.maxBalance)
		{
			return EEconomyError::AboveMaximum;
		}
		if (!controlled || change >= 0)
		{
			continue;
		}
		const int64_t sent = change == std::numeric_limits<int64_t>::min() ? std::numeric_limits<int64_t>::max()
																		   : -change;
		for (const FLimit& limit : mState.accounts.at(key.first).limits)
		{
			if (limit.resource != key.second)
			{
				continue;
			}
			if (sent > limit.maxPerTransaction)
			{
				return EEconomyError::LimitExceeded;
			}
			if (limit.period > 0)
			{
				// Periods are fixed windows: ticks 0 to period-1, period to 2*period-1...
				const int64_t start = mState.tick - mState.tick % limit.period;
				if (EconomyUtil::AddSaturated(SentSinceLocked(key.first, key.second, start), sent) >
					limit.maxPerPeriod)
				{
					return EEconomyError::LimitExceeded;
				}
			}
		}
	}
	return CheckCapacityLocked(changes);
}

int64_t FEconomy::SentSinceLocked(const std::string& account, const std::string& resource, int64_t fromTick) const
{
	const auto own = mHistory.find(account);
	if (own == mHistory.end())
	{
		return 0;
	}
	int64_t sent = 0;
	// Ticks never go back, so the period is at the end of the history.
	for (auto it = own->second.rbegin(); it != own->second.rend(); ++it)
	{
		const FTransaction& transaction = mState.ledger[*it];
		if (transaction.tick < fromTick)
		{
			break;
		}
		if (transaction.type == ETransactionType::Move || transaction.type == ETransactionType::Adjust)
		{
			continue;
		}
		int64_t net = 0;
		for (const FPosting& posting : transaction.postings)
		{
			if (posting.account == account && posting.resource == resource)
			{
				net = EconomyUtil::AddSaturated(net, posting.amount);
			}
		}
		if (net < 0)
		{
			sent = EconomyUtil::AddSaturated(sent, -(net + 1));
			sent = EconomyUtil::AddSaturated(sent, 1);
		}
	}
	return sent;
}

FEconomyResult FEconomy::PostLocked(FTransaction transaction)
{
	FChanges changes;
	const EEconomyError error = CheckLocked(transaction.type, transaction.postings, changes);
	if (error != EEconomyError::None)
	{
		return {error};
	}
	for (const auto& [key, change] : changes) // the checked net values, so no step on the way can overflow
	{
		if ((mState.balances[key] += change) == 0)
		{
			mState.balances.erase(key);
		}
	}
	return AppendLocked(std::move(transaction));
}

FEconomyResult FEconomy::AppendLocked(FTransaction transaction)
{
	transaction.id = static_cast<int64_t>(mState.ledger.size()) + 1;
	transaction.tick = mState.tick;
	if (!transaction.requestKey.empty())
	{
		mRequests[transaction.requestKey] = transaction.id;
	}
	mState.ledger.push_back(std::move(transaction));
	IndexHistoryLocked(mState.ledger.size() - 1);
	return {EEconomyError::None, mState.ledger.back().id, false};
}

void FEconomy::Notify(const FEconomyResult& result)
{
	if (!OnTransaction || result.transactionId == 0 || result.replayed)
	{
		return;
	}
	FTransaction copy;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (static_cast<size_t>(result.transactionId) > mState.ledger.size())
		{
			return; // another thread imported a shorter ledger in between
		}
		copy = mState.ledger[static_cast<size_t>(result.transactionId - 1)];
	}
	OnTransaction(copy);
}
