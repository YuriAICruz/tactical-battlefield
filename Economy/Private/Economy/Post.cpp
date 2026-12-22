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
	FChanges sent; // (account, resource): everything that leaves, not netted against what comes back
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
		if (controlled && posting.amount < 0 && !EconomyUtil::IsSystemId(posting.account))
		{
			int64_t& out = sent[{posting.account, posting.resource}];
			out = EconomyUtil::AddSaturated(EconomyUtil::AddSaturated(out, -(posting.amount + 1)), 1);
		}
	}
	for (const auto& [key, amount] : sent)
	{
		for (const FLimit& limit : mState.accounts.at(key.first).limits)
		{
			if (limit.resource != key.second)
			{
				continue;
			}
			if (amount > limit.maxPerTransaction)
			{
				return EEconomyError::LimitExceeded;
			}
			// Periods are fixed windows: ticks 0 to period-1, period to 2*period-1...
			if (limit.period > 0 && EconomyUtil::AddSaturated(
					SentInPeriodLocked(key.first, key.second, limit.period), amount) > limit.maxPerPeriod)
			{
				return EEconomyError::LimitExceeded;
			}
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
	}
	return CheckCapacityLocked(changes);
}

int64_t FEconomy::SentInPeriodLocked(const std::string& account, const std::string& resource, int64_t period) const
{
	const auto own = mHistory.find(account);
	if (own == mHistory.end())
	{
		return 0;
	}
	const std::vector<size_t>& entries = own->second;
	const int64_t start = mState.tick - mState.tick % period;
	// Each record is counted once; a new window starts from its first record (ticks never go back).
	FSentWindow& window = mSent[{account, resource, period}];
	if (window.start != start)
	{
		const auto first = std::partition_point(entries.begin(), entries.end(),
			[this, start](size_t index) { return mState.ledger[index].tick < start; });
		window = {start, static_cast<size_t>(first - entries.begin()), 0};
	}
	for (; window.seen < entries.size(); ++window.seen)
	{
		const FTransaction& transaction = mState.ledger[entries[window.seen]];
		if (transaction.type == ETransactionType::Move || transaction.type == ETransactionType::Adjust)
		{
			continue;
		}
		for (const FPosting& posting : transaction.postings)
		{
			if (posting.amount < 0 && posting.account == account && posting.resource == resource)
			{
				window.total =
					EconomyUtil::AddSaturated(EconomyUtil::AddSaturated(window.total, -(posting.amount + 1)), 1);
			}
		}
	}
	return window.total;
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
	transaction.hash = RecordHash(transaction, mState.ledger.empty() ? EconomyUtil::kHashStart
																	 : mState.ledger.back().hash);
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
