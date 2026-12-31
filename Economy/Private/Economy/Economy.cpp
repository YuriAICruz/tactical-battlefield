// Accounts, balances, simple movements and records.

#include "Economy/Economy.h"

#include <algorithm>

#include "Economy/Util.h"

FEconomy::FEconomy()
{
	CreateSystemAccounts();
}

void FEconomy::CreateSystemAccounts()
{
	EnsureSystemAccountLocked(EconomyAccounts::kMint);
	EnsureSystemAccountLocked(EconomyAccounts::kSink);
}

void FEconomy::EnsureSystemAccountLocked(const char* id)
{
	mState.accounts[id] = FAccount{id, EOwnerKind::System};
	FStorage storage;
	storage.id = id;
	storage.account = id;
	mState.storages[id] = storage;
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
		// The default storage has the account's id, so both namespaces must be free.
		if (mState.accounts.count(id) != 0 || mState.storages.count(id) != 0)
		{
			return EEconomyError::DuplicateId;
		}
		mState.accounts[id] = FAccount{id, kind};
		FStorage storage;
		storage.id = id;
		storage.account = id;
		mState.storages[id] = storage;
		if (!opening.empty())
		{
			result = MoveLocked(ETransactionType::Opening, EconomyAccounts::kMint, id, opening, {});
			if (!result)
			{
				mState.accounts.erase(id);
				mState.storages.erase(id);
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

int64_t FEconomy::AccountBalanceLocked(const std::string& account, const std::string& resource) const
{
	int64_t total = 0;
	const auto own = mAccountStorages.find(account);
	if (own == mAccountStorages.end())
	{
		return StorageBalanceLocked(account, resource); // only the default storage
	}
	for (const std::string& storage : own->second)
	{
		total = EconomyUtil::AddSaturated(total, StorageBalanceLocked(storage, resource));
	}
	return EconomyUtil::AddSaturated(total, StorageBalanceLocked(account, resource));
}

int64_t FEconomy::GetBalance(const std::string& account, const std::string& resource) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.accounts.count(account) == 0 ? 0 : AccountBalanceLocked(account, resource);
}

std::vector<FQuantity> FEconomy::GetBalances(const std::string& account) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<FQuantity> out;
	if (mState.accounts.count(account) == 0)
	{
		return out;
	}
	// Only the account's own balances are visited, however many resources and accounts there are.
	std::map<std::string, int64_t> totals;
	const auto add = [this, &totals](const std::string& storage)
	{
		for (auto it = mState.balances.lower_bound({storage, std::string()});
			it != mState.balances.end() && it->first.first == storage; ++it)
		{
			totals[it->first.second] = EconomyUtil::AddSaturated(totals[it->first.second], it->second);
		}
	};
	add(account);
	const auto own = mAccountStorages.find(account);
	if (own != mAccountStorages.end())
	{
		for (const std::string& storage : own->second)
		{
			add(storage);
		}
	}
	for (const auto& [id, amount] : totals)
	{
		if (amount != 0)
		{
			out.push_back({id, amount});
		}
	}
	return out;
}

FEconomyResult FEconomy::MoveLocked(ETransactionType type, const std::string& from, const std::string& to,
	const std::vector<FQuantity>& amounts, const std::string& requestKey, const std::string& item)
{
	uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(type));
	if (!item.empty())
	{
		hash = EconomyUtil::Hash(hash, item);
	}
	hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, from), to);
	for (const FQuantity& quantity : amounts)
	{
		hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, quantity.resource), static_cast<uint64_t>(quantity.amount));
	}
	if (const auto replay = ReplayLocked(requestKey, hash))
	{
		return *replay;
	}
	const auto source = mState.storages.find(from);
	const auto target = mState.storages.find(to);
	if (source == mState.storages.end() || target == mState.storages.end())
	{
		return {EEconomyError::UnknownAccount};
	}
	if (from == to || amounts.empty())
	{
		return {EEconomyError::InvalidArgument};
	}
	FTransaction transaction;
	transaction.type = type;
	transaction.requestKey = requestKey;
	transaction.requestHash = hash;
	transaction.item = item;
	std::vector<FQuantity> left;
	FChanges pending;
	const EOverflowPolicy policy = target->second.overflow;
	for (const FQuantity& quantity : amounts)
	{
		if (quantity.amount <= 0)
		{
			return {EEconomyError::InvalidArgument};
		}
		if (mState.resources.count(quantity.resource) == 0)
		{
			return {EEconomyError::UnknownResource};
		}
		int64_t received = quantity.amount;
		if (policy != EOverflowPolicy::Refuse)
		{
			received = std::min(received, RoomLocked(to, quantity.resource, pending));
		}
		// Partial leaves the rest at the source; Discard takes it all and loses the rest.
		const int64_t sent = policy == EOverflowPolicy::Partial ? received : quantity.amount;
		if (received != quantity.amount)
		{
			left.push_back({quantity.resource, quantity.amount - received});
		}
		if (sent == 0)
		{
			continue;
		}
		transaction.postings.push_back({from, source->second.account, quantity.resource, -sent});
		if (received != 0)
		{
			transaction.postings.push_back({to, target->second.account, quantity.resource, received});
			pending[{to, quantity.resource}] += received;
		}
		if (sent != received)
		{
			transaction.postings.push_back(
				{EconomyAccounts::kSink, EconomyAccounts::kSink, quantity.resource, sent - received});
		}
	}
	if (transaction.postings.empty())
	{
		return {EEconomyError::OverCapacity};
	}
	if (const EEconomyError error = AddFeesLocked(transaction, from); error != EEconomyError::None)
	{
		return {error};
	}
	FEconomyResult result = PostLocked(std::move(transaction));
	if (result)
	{
		result.left = std::move(left);
	}
	return result;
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

FEconomyResult FEconomy::Grant(const std::string& storage, const std::vector<FQuantity>& amounts,
	const std::string& requestKey)
{
	return MoveSystem(ETransactionType::Grant, EconomyAccounts::kMint, storage, storage, amounts, requestKey);
}

FEconomyResult FEconomy::Consume(const std::string& storage, const std::vector<FQuantity>& amounts,
	const std::string& requestKey)
{
	return MoveSystem(ETransactionType::Consume, storage, EconomyAccounts::kSink, storage, amounts, requestKey);
}

FEconomyResult FEconomy::Move(const std::string& from, const std::string& to, const std::vector<FQuantity>& amounts,
	const std::string& requestKey)
{
	{
		std::lock_guard<std::mutex> lock(mMutex);
		const auto source = mState.storages.find(from);
		const auto target = mState.storages.find(to);
		if (source != mState.storages.end() && target != mState.storages.end() &&
			source->second.account != target->second.account)
		{
			return {EEconomyError::InvalidArgument}; // between accounts it is a transfer
		}
	}
	return MoveSystem(ETransactionType::Move, from, to, from, amounts, requestKey);
}

int64_t FEconomy::GetTick() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.tick;
}

FEconomyState FEconomy::Export(int64_t afterId) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const size_t skip = std::min(static_cast<size_t>(std::max<int64_t>(afterId, 0)), mState.ledger.size());
	/** Holds the history out of the state while the rest is copied; puts it back even if the copy throws. */
	struct FAside
	{
		std::vector<FTransaction>& live;
		std::vector<FTransaction> held;
		explicit FAside(std::vector<FTransaction>& ledger) : live(ledger) { live.swap(held); }
		~FAside() { live.swap(held); }
	};
	const FAside aside(mState.ledger);
	FEconomyState state = mState;
	// A record's id is its position plus one (Import refuses anything else), so `skip` leaves out the ids up to afterId.
	state.ledger.assign(aside.held.begin() + static_cast<std::ptrdiff_t>(skip), aside.held.end());
	return state;
}

EEconomyError FEconomy::Import(const FEconomyState& state)
{
	if (!IsConsistent(state))
	{
		return EEconomyError::CorruptData;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	mState = state;
	CreateSystemAccounts();
	RebuildIndexesLocked();
	return EEconomyError::None;
}

void FEconomy::RebuildIndexesLocked()
{
	mRequests.clear();
	mAccountStorages.clear();
	mHistory.clear();
	mSent.clear();
	mRefunded.clear();
	for (size_t i = 0; i < mState.ledger.size(); ++i)
	{
		const FTransaction& transaction = mState.ledger[i];
		if (!transaction.requestKey.empty())
		{
			mRequests[transaction.requestKey] = transaction.id;
		}
		IndexHistoryLocked(i);
	}
	for (const auto& [id, storage] : mState.storages)
	{
		if (id != storage.account)
		{
			mAccountStorages[storage.account].push_back(id);
		}
	}
}
