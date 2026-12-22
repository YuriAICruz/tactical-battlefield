// Transfers, sources, multi-resource exchanges, time and history.

#include "Economy/Economy.h"

#include <algorithm>
#include <iterator>

#include "Economy/Math.h"
#include "Economy/Util.h"

FEconomyResult FEconomy::Transfer(const std::string& from, const std::string& to,
	const std::vector<FQuantity>& amounts, const std::string& requestKey)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		const auto source = mState.storages.find(from);
		const auto target = mState.storages.find(to);
		if (source != mState.storages.end() && target != mState.storages.end() &&
			(source->second.account == target->second.account || EconomyUtil::IsSystemId(from) ||
				EconomyUtil::IsSystemId(to)))
		{
			return {EEconomyError::InvalidArgument};
		}
		for (const FQuantity& quantity : amounts)
		{
			const auto resource = mState.resources.find(quantity.resource);
			if (resource != mState.resources.end() && !resource->second.transferable)
			{
				return {EEconomyError::NotAllowed};
			}
		}
		result = MoveLocked(ETransactionType::Transfer, from, to, amounts, requestKey);
	}
	Notify(result);
	return result;
}

EEconomyError FEconomy::RegisterSource(const FSource& source)
{
	if (!EconomyUtil::IsValidId(source.id) || source.maxPerRequest <= 0)
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.sources.count(source.id) != 0)
	{
		return EEconomyError::DuplicateId;
	}
	mState.sources[source.id] = source;
	return EEconomyError::None;
}

FEconomyResult FEconomy::Earn(const std::string& storage, const std::string& source,
	const std::vector<FQuantity>& amounts, const std::string& requestKey)
{
	{
		std::lock_guard<std::mutex> lock(mMutex);
		const auto found = mState.sources.find(source);
		if (found == mState.sources.end())
		{
			return {EEconomyError::NotAllowed};
		}
		const std::vector<std::string>& allowed = found->second.resources;
		for (const FQuantity& quantity : amounts)
		{
			if ((!allowed.empty() && std::find(allowed.begin(), allowed.end(), quantity.resource) == allowed.end()) ||
				quantity.amount > found->second.maxPerRequest)
			{
				return {EEconomyError::NotAllowed};
			}
		}
	}
	return MoveSystem(ETransactionType::Earn, EconomyAccounts::kMint, storage, storage, amounts, requestKey);
}

FEconomyResult FEconomy::Exchange(const FExchange& request)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		result = ExchangeLocked(request);
	}
	Notify(result);
	return result;
}

int64_t FEconomy::CostLocked(const std::string& storage, const FCost& cost) const
{
	if (cost.percentBp <= 0)
	{
		return cost.amount;
	}
	const int64_t held = std::max<int64_t>(StorageBalanceLocked(storage, cost.resource), 0);
	// At most 100% of an int64, so it always fits.
	return EconomyMath::MulDiv(held, cost.percentBp, EconomyMath::kBasisPoints, true).value_or(held);
}

int64_t FEconomy::SpendableLocked(const std::string& storage, const std::string& account, const std::string& resource,
	const FChanges& pending) const
{
	const auto definition = mState.resources.find(resource);
	if (definition == mState.resources.end())
	{
		return 0;
	}
	const int64_t floor = definition->second.minBalance;
	const auto planned = pending.find({storage, resource});
	const int64_t change = planned == pending.end() ? 0 : planned->second;
	const int64_t inStorage = EconomyUtil::AddSaturated(StorageBalanceLocked(storage, resource), change);
	const int64_t inAccount = EconomyUtil::AddSaturated(AccountBalanceLocked(account, resource), change);
	const auto above = [](int64_t balance, int64_t bound) -> int64_t // how far balance is over bound
	{
		if (balance <= bound)
		{
			return 0;
		}
		if (bound < 0 && balance > std::numeric_limits<int64_t>::max() + bound)
		{
			return std::numeric_limits<int64_t>::max();
		}
		return balance - bound;
	};
	return std::min(above(inStorage, std::min<int64_t>(floor, 0)), above(inAccount, floor));
}

FEconomyResult FEconomy::ExchangeLocked(const FExchange& request)
{
	uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(ETransactionType::Trade));
	hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, request.storage), request.counterparty);
	hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(request.partial));
	for (const FNeed& need : request.needs)
	{
		hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(need.choice));
		for (const std::vector<FCost>& option : need.options)
		{
			hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(option.size()));
			for (const FCost& cost : option)
			{
				hash = EconomyUtil::Hash(hash, cost.resource);
				hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(cost.amount));
				hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(cost.percentBp));
				hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(cost.keep));
			}
		}
	}
	for (const FQuantity& reward : request.rewards)
	{
		hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, reward.resource), static_cast<uint64_t>(reward.amount));
	}
	if (const auto replay = ReplayLocked(request.requestKey, hash))
	{
		return *replay;
	}

	const auto own = mState.storages.find(request.storage);
	const std::string costsTo = request.counterparty.empty() ? EconomyAccounts::kSink : request.counterparty;
	const std::string rewardsFrom = request.counterparty.empty() ? EconomyAccounts::kMint : request.counterparty;
	const auto other = mState.storages.find(costsTo);
	if (own == mState.storages.end() || other == mState.storages.end())
	{
		return {EEconomyError::UnknownAccount};
	}
	const std::string& account = own->second.account;
	if (EconomyUtil::IsSystemId(request.storage) || (!request.counterparty.empty() &&
			(EconomyUtil::IsSystemId(request.counterparty) || other->second.account == account)))
	{
		return {EEconomyError::InvalidArgument};
	}

	FTransaction transaction;
	transaction.type = ETransactionType::Trade;
	transaction.requestKey = request.requestKey;
	transaction.requestHash = hash;
	std::vector<FQuantity> left;
	FChanges pending; // what this request has planned so far

	const auto move = [&](const std::string& from, const std::string& to, const std::string& resource, int64_t amount)
	{
		if (amount > 0)
		{
			transaction.postings.push_back({from, mState.storages.at(from).account, resource, -amount});
			transaction.postings.push_back({to, mState.storages.at(to).account, resource, amount});
			pending[{from, resource}] -= amount;
			pending[{to, resource}] += amount;
		}
	};
	const auto check = [&](const std::string& resource) -> EEconomyError
	{
		const auto found = mState.resources.find(resource);
		if (found == mState.resources.end())
		{
			return EEconomyError::UnknownResource;
		}
		return !request.counterparty.empty() && !found->second.transferable ? EEconomyError::NotAllowed
																			: EEconomyError::None;
	};

	for (const FNeed& need : request.needs)
	{
		if (need.options.empty() || need.choice >= static_cast<int32_t>(need.options.size()))
		{
			return {EEconomyError::InvalidArgument};
		}
		for (const std::vector<FCost>& option : need.options)
		{
			for (const FCost& cost : option)
			{
				if (cost.amount < 0 || cost.percentBp < 0 || cost.percentBp > EconomyMath::kBasisPoints ||
					(cost.amount == 0) == (cost.percentBp == 0))
				{
					return {EEconomyError::InvalidArgument}; // exactly one of a quantity and a percentage
				}
				if (const EEconomyError error = check(cost.resource); error != EEconomyError::None)
				{
					return {error};
				}
			}
		}
		// What an option is missing: two lines of one resource add up.
		const auto missing = [&](const std::vector<FCost>& option)
		{
			std::map<std::string, int64_t> wanted;
			std::vector<FQuantity> short_by;
			for (const FCost& cost : option)
			{
				const int64_t amount = CostLocked(request.storage, cost);
				int64_t& total = wanted[cost.resource];
				const int64_t spendable = SpendableLocked(request.storage, account, cost.resource, pending);
				const int64_t needed = cost.keep ? amount : EconomyUtil::AddSaturated(total, amount);
				const int64_t held = cost.keep
					? std::max<int64_t>(StorageBalanceLocked(request.storage, cost.resource), 0)
					: spendable;
				if (needed > held)
				{
					short_by.push_back({cost.resource, needed - held});
				}
				if (!cost.keep)
				{
					total = needed;
				}
			}
			return short_by;
		};
		int32_t chosen = need.choice;
		if (chosen < 0)
		{
			chosen = 0;
			for (size_t i = 0; i < need.options.size(); ++i)
			{
				if (missing(need.options[i]).empty())
				{
					chosen = static_cast<int32_t>(i);
					break;
				}
			}
		}
		const std::vector<FCost>& option = need.options[static_cast<size_t>(chosen)];
		const std::vector<FQuantity> short_by = missing(option);
		if (!short_by.empty() && !request.partial)
		{
			FEconomyResult refused{EEconomyError::BelowMinimum};
			refused.left = short_by;
			return refused;
		}
		for (const FCost& cost : option)
		{
			if (cost.keep)
			{
				continue;
			}
			const int64_t amount = CostLocked(request.storage, cost);
			const int64_t paid = std::min(amount, SpendableLocked(request.storage, account, cost.resource, pending));
			if (paid < amount)
			{
				left.push_back({cost.resource, amount - paid});
			}
			move(request.storage, costsTo, cost.resource, paid);
		}
	}

	for (const FQuantity& reward : request.rewards)
	{
		if (reward.amount <= 0)
		{
			return {EEconomyError::InvalidArgument};
		}
		if (const EEconomyError error = check(reward.resource); error != EEconomyError::None)
		{
			return {error};
		}
		int64_t given = reward.amount;
		if (request.partial)
		{
			given = std::min(given, RoomLocked(request.storage, reward.resource, pending));
			if (!request.counterparty.empty())
			{
				given = std::min(given,
					SpendableLocked(rewardsFrom, other->second.account, reward.resource, pending));
			}
		}
		if (given < reward.amount)
		{
			left.push_back({reward.resource, reward.amount - given});
		}
		move(rewardsFrom, request.storage, reward.resource, given);
	}

	FEconomyResult result;
	if (!transaction.postings.empty())
	{
		result = PostLocked(std::move(transaction));
	}
	if (result)
	{
		result.left = std::move(left);
	}
	return result;
}

EEconomyError FEconomy::AdvanceTo(int64_t tick)
{
	std::lock_guard<std::mutex> lock(mMutex);
	if (tick < mState.tick)
	{
		return EEconomyError::InvalidArgument; // time does not go back
	}
	mState.tick = tick;
	return EEconomyError::None;
}

std::vector<FTransaction> FEconomy::GetHistory(const FHistoryFilter& filter) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<FTransaction> out;
	const auto matches = [&filter](const FTransaction& transaction)
	{
		return (!filter.type || transaction.type == *filter.type) && transaction.tick >= filter.fromTick &&
			transaction.tick <= filter.toTick;
	};
	if (filter.account.empty())
	{
		std::copy_if(mState.ledger.begin(), mState.ledger.end(), std::back_inserter(out), matches);
		return out;
	}
	const auto own = mHistory.find(filter.account);
	if (own != mHistory.end())
	{
		for (const size_t index : own->second)
		{
			if (matches(mState.ledger[index]))
			{
				out.push_back(mState.ledger[index]);
			}
		}
	}
	return out;
}

void FEconomy::IndexHistoryLocked(size_t index)
{
	for (const FPosting& posting : mState.ledger[index].postings)
	{
		std::vector<size_t>& entries = mHistory[posting.account];
		if (entries.empty() || entries.back() != index)
		{
			entries.push_back(index);
		}
	}
}
