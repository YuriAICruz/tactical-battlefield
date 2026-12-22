// Storages: where an account keeps its resources, and how much fits there.

#include "Economy/Economy.h"

#include <algorithm>

#include "Economy/Util.h"

namespace
{
bool IsValidStorage(const FStorage& storage)
{
	const auto negative = [](const auto& entry) { return entry.second < 0; };
	return EconomyUtil::IsValidId(storage.id) && storage.maxWeight >= 0 && storage.maxVolume >= 0 &&
		std::none_of(storage.maxByResource.begin(), storage.maxByResource.end(), negative) &&
		std::none_of(storage.maxByCategory.begin(), storage.maxByCategory.end(), negative);
}

/** How many more units of `unit` size fit in `room`. */
int64_t UnitsIn(int64_t room, int64_t unit)
{
	return unit == 0 ? std::numeric_limits<int64_t>::max() : std::max<int64_t>(room, 0) / unit;
}
}

EEconomyError FEconomy::CreateStorage(const FStorage& storage)
{
	if (!IsValidStorage(storage))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.storages.count(storage.id) != 0)
	{
		return EEconomyError::DuplicateId;
	}
	if (mState.accounts.count(storage.account) == 0)
	{
		return EEconomyError::UnknownAccount;
	}
	if (EconomyUtil::IsSystemId(storage.account))
	{
		return EEconomyError::InvalidArgument;
	}
	mState.storages[storage.id] = storage;
	mAccountStorages[storage.account].push_back(storage.id);
	return EEconomyError::None;
}

EEconomyError FEconomy::UpdateStorage(const FStorage& storage)
{
	if (!IsValidStorage(storage))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.storages.find(storage.id);
	if (found == mState.storages.end())
	{
		return EEconomyError::UnknownStorage;
	}
	if (found->second.account != storage.account)
	{
		return EEconomyError::InvalidArgument; // a storage does not change owner
	}
	found->second = storage; // what is already inside stays, even over a new limit
	return EEconomyError::None;
}

std::optional<FStorage> FEconomy::FindStorage(const std::string& id) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.storages.find(id);
	if (found == mState.storages.end())
	{
		return std::nullopt;
	}
	return found->second;
}

std::vector<FStorage> FEconomy::GetStorages(const std::string& account) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<std::string> ids;
	const auto own = mAccountStorages.find(account);
	if (own != mAccountStorages.end())
	{
		ids = own->second;
	}
	if (mState.storages.count(account) != 0)
	{
		ids.push_back(account);
	}
	std::sort(ids.begin(), ids.end());
	std::vector<FStorage> out;
	for (const std::string& id : ids)
	{
		out.push_back(mState.storages.at(id));
	}
	return out;
}

int64_t FEconomy::GetStorageBalance(const std::string& storage, const std::string& resource) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return StorageBalanceLocked(storage, resource);
}

FStorageUsage FEconomy::GetStorageUsage(const std::string& storage) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	FStorageUsage usage;
	for (auto it = mState.balances.lower_bound({storage, std::string()});
		it != mState.balances.end() && it->first.first == storage; ++it)
	{
		const FResourceDef& definition = mState.resources.at(it->first.second);
		const int64_t held = std::max<int64_t>(it->second, 0); // a debt takes no room
		usage.weight = EconomyUtil::AddSaturated(usage.weight, EconomyUtil::MulSaturated(held, definition.weight));
		usage.volume = EconomyUtil::AddSaturated(usage.volume, EconomyUtil::MulSaturated(held, definition.volume));
	}
	return usage;
}

int64_t FEconomy::RoomLocked(const std::string& storage, const std::string& resource, const FChanges& pending) const
{
	const auto found = mState.storages.find(storage);
	if (found == mState.storages.end())
	{
		return std::numeric_limits<int64_t>::max(); // system storages hold anything
	}
	const FStorage& limits = found->second;
	const FResourceDef& incoming = mState.resources.at(resource);
	// What the storage would hold after the changes already planned.
	std::map<std::string, int64_t> held;
	for (auto it = mState.balances.lower_bound({storage, std::string()});
		it != mState.balances.end() && it->first.first == storage; ++it)
	{
		held[it->first.second] = it->second;
	}
	for (auto it = pending.lower_bound({storage, std::string()});
		it != pending.end() && it->first.first == storage; ++it)
	{
		held[it->first.second] = EconomyUtil::AddSaturated(held[it->first.second], it->second);
	}
	int64_t weight = 0;
	int64_t volume = 0;
	int64_t inCategory = 0;
	for (const auto& [id, amount] : held)
	{
		const FResourceDef& definition = mState.resources.at(id);
		const int64_t units = std::max<int64_t>(amount, 0);
		weight = EconomyUtil::AddSaturated(weight, EconomyUtil::MulSaturated(units, definition.weight));
		volume = EconomyUtil::AddSaturated(volume, EconomyUtil::MulSaturated(units, definition.volume));
		if (definition.category == incoming.category)
		{
			inCategory = EconomyUtil::AddSaturated(inCategory, units);
		}
	}
	// The strictest limit wins.
	int64_t room = std::numeric_limits<int64_t>::max();
	const auto byResource = limits.maxByResource.find(resource);
	if (byResource != limits.maxByResource.end())
	{
		room = std::min(room, std::max<int64_t>(byResource->second - std::max<int64_t>(held[resource], 0), 0));
	}
	const auto byCategory = limits.maxByCategory.find(incoming.category);
	if (byCategory != limits.maxByCategory.end())
	{
		room = std::min(room, std::max<int64_t>(byCategory->second - inCategory, 0));
	}
	if (limits.maxWeight != std::numeric_limits<int64_t>::max())
	{
		room = std::min(room, UnitsIn(limits.maxWeight - weight, incoming.weight));
	}
	if (limits.maxVolume != std::numeric_limits<int64_t>::max())
	{
		room = std::min(room, UnitsIn(limits.maxVolume - volume, incoming.volume));
	}
	return room;
}

EEconomyError FEconomy::CheckCapacityLocked(const FChanges& changes) const
{
	for (const auto& [key, change] : changes)
	{
		if (change <= 0)
		{
			continue; // only what comes in needs room
		}
		FChanges others = changes; // the room left once everything else of the request has happened
		others.erase(key);
		if (change > RoomLocked(key.first, key.second, others))
		{
			return EEconomyError::OverCapacity;
		}
	}
	return EEconomyError::None;
}
