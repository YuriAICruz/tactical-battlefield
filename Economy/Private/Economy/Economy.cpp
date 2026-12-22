// Accounts, balances, movements and records.

#include "Economy/Economy.h"

#include "Economy/Util.h"

FEconomy::FEconomy()
{
	CreateSystemAccounts();
}

void FEconomy::CreateSystemAccounts()
{
	for (const char* id : {EconomyAccounts::kMint, EconomyAccounts::kSink})
	{
		mState.accounts[id] = FAccount{id, EOwnerKind::System};
	}
}

EEconomyError FEconomy::CreateAccount(const std::string& id, EOwnerKind kind, const std::vector<FQuantity>& opening)
{
	if (!EconomyUtil::IsValidId(id) || kind == EOwnerKind::System)
	{
		return EEconomyError::InvalidArgument;
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		if (mState.accounts.count(id) != 0)
		{
			return EEconomyError::DuplicateId;
		}
		mState.accounts[id] = FAccount{id, kind};
		if (!opening.empty())
		{
			result = MoveLocked(ETransactionType::Opening, EconomyAccounts::kMint, id, opening, {});
			if (!result)
			{
				mState.accounts.erase(id);
				return result.error;
			}
		}
	}
	Notify(result);
	return EEconomyError::None;
}

std::optional<FAccount> FEconomy::FindAccount(const std::string& id) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.accounts.find(id);
	if (found == mState.accounts.end())
	{
		return std::nullopt;
	}
	return found->second;
}

std::vector<FAccount> FEconomy::GetAccounts() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<FAccount> out;
	for (const auto& [id, account] : mState.accounts)
	{
		out.push_back(account);
	}
	return out;
}

int64_t FEconomy::StorageBalanceLocked(const std::string& storage, const std::string& resource) const
{
	const auto found = mState.balances.find({storage, resource});
	return found == mState.balances.end() ? 0 : found->second;
}

int64_t FEconomy::GetBalance(const std::string& account, const std::string& resource) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return StorageBalanceLocked(account, resource);
}

std::vector<FQuantity> FEconomy::GetBalances(const std::string& account) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<FQuantity> out;
	for (auto it = mState.balances.lower_bound({account, std::string()});
		it != mState.balances.end() && it->first.first == account; ++it)
	{
		out.push_back({it->first.second, it->second});
	}
	return out;
}

FEconomyResult FEconomy::MoveLocked(ETransactionType type, const std::string& from, const std::string& to,
	const std::vector<FQuantity>& amounts, const std::string& requestKey)
{
	if (mState.accounts.count(from) == 0 || mState.accounts.count(to) == 0)
	{
		return {EEconomyError::UnknownAccount};
	}
	if (from == to || amounts.empty())
	{
		return {EEconomyError::InvalidArgument};
	}
	FRequest request{type, requestKey, {}};
	for (const FQuantity& quantity : amounts)
	{
		if (quantity.amount <= 0)
		{
			return {EEconomyError::InvalidArgument};
		}
		request.postings.push_back({from, quantity.resource, -quantity.amount});
		request.postings.push_back({to, quantity.resource, quantity.amount});
	}
	return PostLocked(request);
}

EEconomyError FEconomy::CheckLocked(const std::vector<FPosting>& postings,
	std::map<std::pair<std::string, std::string>, int64_t>& changes) const
{
	// The net change of each balance: one request may touch a balance more than once.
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
		int64_t& change = changes[{posting.storage, posting.resource}];
		if (!EconomyUtil::AddChecked(change, posting.amount, change))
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
		if (EconomyUtil::IsSystemId(key.first))
		{
			continue; // system accounts have no bounds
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
	return EEconomyError::None;
}

FEconomyResult FEconomy::PostLocked(const FRequest& request)
{
	if (!request.requestKey.empty())
	{
		const auto used = mRequests.find(request.requestKey);
		if (used != mRequests.end())
		{
			const FTransaction& first = mState.ledger[static_cast<size_t>(used->second - 1)];
			bool same = first.type == request.type && first.postings.size() == request.postings.size();
			for (size_t i = 0; same && i < first.postings.size(); ++i)
			{
				same = first.postings[i].storage == request.postings[i].storage &&
					first.postings[i].resource == request.postings[i].resource &&
					first.postings[i].amount == request.postings[i].amount;
			}
			if (!same)
			{
				return {EEconomyError::DuplicateRequest};
			}
			return {EEconomyError::None, first.id, true};
		}
	}
	std::map<std::pair<std::string, std::string>, int64_t> changes;
	const EEconomyError error = CheckLocked(request.postings, changes);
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
	FTransaction transaction;
	transaction.id = static_cast<int64_t>(mState.ledger.size()) + 1;
	transaction.type = request.type;
	transaction.tick = mState.tick;
	transaction.requestKey = request.requestKey;
	transaction.postings = request.postings;
	if (!request.requestKey.empty())
	{
		mRequests[request.requestKey] = transaction.id;
	}
	mState.ledger.push_back(std::move(transaction));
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

FEconomyResult FEconomy::MoveSystem(ETransactionType type, const std::string& from, const std::string& to,
	const std::string& client, const std::vector<FQuantity>& amounts, const std::string& requestKey)
{
	if (EconomyUtil::IsSystemId(client))
	{
		return {EEconomyError::InvalidArgument};
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		result = MoveLocked(type, from, to, amounts, requestKey);
	}
	Notify(result);
	return result;
}

FEconomyResult FEconomy::Grant(const std::string& account, const std::vector<FQuantity>& amounts,
	const std::string& requestKey)
{
	return MoveSystem(ETransactionType::Grant, EconomyAccounts::kMint, account, account, amounts, requestKey);
}

FEconomyResult FEconomy::Consume(const std::string& account, const std::vector<FQuantity>& amounts,
	const std::string& requestKey)
{
	return MoveSystem(ETransactionType::Consume, account, EconomyAccounts::kSink, account, amounts, requestKey);
}

int64_t FEconomy::GetTick() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.tick;
}

FEconomyState FEconomy::Export() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState;
}

EEconomyError FEconomy::Import(const FEconomyState& state)
{
	// Ids are positions: a request key looks its transaction up by them.
	for (size_t i = 0; i < state.ledger.size(); ++i)
	{
		if (state.ledger[i].id != static_cast<int64_t>(i) + 1)
		{
			return EEconomyError::CorruptData;
		}
	}
	std::lock_guard<std::mutex> lock(mMutex);
	mState = state;
	CreateSystemAccounts();
	mRequests.clear();
	for (const FTransaction& transaction : mState.ledger)
	{
		if (!transaction.requestKey.empty())
		{
			mRequests[transaction.requestKey] = transaction.id;
		}
	}
	return EEconomyError::None;
}
