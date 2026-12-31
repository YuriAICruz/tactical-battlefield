// Resource definitions and amount text.

#include "Economy/Economy.h"

#include <algorithm>
#include "Economy/Util.h"

namespace
{
bool IsValidDefinition(const FResourceDef& definition)
{
	return EconomyUtil::IsValidId(definition.id) && definition.decimals >= 0 &&
		definition.decimals <= EconomyUtil::kMaxDecimals && definition.minBalance <= definition.maxBalance &&
		definition.maxBalance >= 0 && definition.weight >= 0 && definition.volume >= 0 && definition.value >= 0;
}

/** The missing display names default to the id and the name. */
FResourceDef WithDefaults(FResourceDef definition)
{
	if (definition.name.empty())
	{
		definition.name = definition.id;
	}
	if (definition.pluralName.empty())
	{
		definition.pluralName = definition.name;
	}
	definition.retired = false;
	return definition;
}
}

EEconomyError FEconomy::RegisterResource(const FResourceDef& definition)
{
	if (!IsValidDefinition(definition))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.resources.count(definition.id) != 0)
	{
		return EEconomyError::DuplicateId;
	}
	mState.resources[definition.id] = WithDefaults(definition);
	return EEconomyError::None;
}

EEconomyError FEconomy::UpdateResource(const FResourceDef& definition)
{
	if (!IsValidDefinition(definition))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.resources.find(definition.id);
	if (found == mState.resources.end())
	{
		return EEconomyError::UnknownResource;
	}
	if (found->second.retired)
	{
		return EEconomyError::ResourceRetired;
	}
	if (found->second.decimals != definition.decimals)
	{
		for (const FTransaction& transaction : mState.ledger)
		{
			for (const FPosting& posting : transaction.postings)
			{
				if (posting.resource == definition.id)
				{
					return EEconomyError::ResourceInUse;
				}
			}
		}
	}
	// A new value or precision must not turn an existing rate into a source of value.
	for (const auto& [pair, conversion] : mState.conversions)
	{
		if (pair.first != definition.id && pair.second != definition.id)
		{
			continue;
		}
		const FResourceDef& from = pair.first == definition.id ? definition : mState.resources.at(pair.first);
		const FResourceDef& to = pair.second == definition.id ? definition : mState.resources.at(pair.second);
		if (!IsFairRate(from, to, conversion.num, conversion.den))
		{
			return EEconomyError::NotAllowed;
		}
	}
	const bool enabled = found->second.enabled;
	found->second = WithDefaults(definition);
	found->second.enabled = enabled;
	return EEconomyError::None;
}

bool FEconomy::IsUsedLocked(const std::string& resource) const
{
	// System balances only mirror the others, so they do not keep a resource in use.
	for (const auto& [key, amount] : mState.balances)
	{
		if (key.second == resource && amount != 0 && !EconomyUtil::IsSystemId(key.first))
		{
			return true;
		}
	}
	for (const auto& [pair, conversion] : mState.conversions)
	{
		if (pair.first == resource || pair.second == resource)
		{
			return true;
		}
	}
	for (const auto& [key, rule] : mState.fees)
	{
		if (key.second == resource)
		{
			return true;
		}
	}
	for (const auto& [key, price] : mState.prices)
	{
		const auto asks = [&resource](const FPriceLine& line) { return line.resource == resource; };
		if (key.second == resource || std::any_of(price.buy.begin(), price.buy.end(), asks) ||
			std::any_of(price.sell.begin(), price.sell.end(), asks))
		{
			return true;
		}
	}
	for (const auto& [id, schedule] : mState.schedules)
	{
		if (schedule.resource == resource)
		{
			return true;
		}
	}
	for (const auto& [id, loan] : mState.loans)
	{
		if (loan.resource == resource && (loan.outstanding > 0 || loan.interest > 0 || loan.penalty > 0))
		{
			return true;
		}
	}
	for (const auto& [id, discount] : mState.discounts)
	{
		if (discount.item == resource || (discount.amount != 0 && discount.resource == resource))
		{
			return true;
		}
	}
	return false;
}

EEconomyError FEconomy::RemoveResource(const std::string& id)
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.resources.find(id);
	if (found == mState.resources.end())
	{
		return EEconomyError::UnknownResource;
	}
	if (found->second.retired)
	{
		return EEconomyError::ResourceRetired;
	}
	if (IsUsedLocked(id))
	{
		return EEconomyError::ResourceInUse;
	}
	found->second.retired = true;
	found->second.enabled = false;
	return EEconomyError::None;
}

EEconomyError FEconomy::SetResourceEnabled(const std::string& id, bool enabled)
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.resources.find(id);
	if (found == mState.resources.end())
	{
		return EEconomyError::UnknownResource;
	}
	if (found->second.retired)
	{
		return EEconomyError::ResourceRetired;
	}
	found->second.enabled = enabled;
	return EEconomyError::None;
}

std::optional<FResourceDef> FEconomy::FindResource(const std::string& id) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.resources.find(id);
	if (found == mState.resources.end() || found->second.retired)
	{
		return std::nullopt;
	}
	return found->second;
}

std::vector<FResourceDef> FEconomy::GetResources() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	std::vector<FResourceDef> out;
	for (const auto& [id, definition] : mState.resources)
	{
		if (!definition.retired)
		{
			out.push_back(definition);
		}
	}
	return out;
}

std::string FEconomy::NameFor(const FResourceDef& definition, int64_t amount)
{
	int64_t one = 1;
	for (int32_t i = 0; i < definition.decimals; ++i)
	{
		one *= 10;
	}
	return amount == one ? definition.name : definition.pluralName;
}

std::string FEconomy::FormatAmount(const FResourceDef& definition, int64_t amount)
{
	const bool negative = amount < 0;
	// Unsigned, so that the smallest int64 has a magnitude.
	const uint64_t magnitude = negative ? 0ull - static_cast<uint64_t>(amount) : static_cast<uint64_t>(amount);
	std::string digits = std::to_string(magnitude);
	const size_t decimals = static_cast<size_t>(definition.decimals);
	if (decimals > 0)
	{
		if (digits.size() <= decimals)
		{
			digits.insert(0, decimals + 1 - digits.size(), '0');
		}
		digits.insert(digits.size() - decimals, ".");
	}
	return negative ? "-" + digits : digits;
}

std::optional<int64_t> FEconomy::ParseAmount(const FResourceDef& definition, const std::string& text)
{
	size_t at = 0;
	const bool negative = !text.empty() && text[0] == '-';
	if (negative)
	{
		at = 1;
	}
	const uint64_t limit = static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + (negative ? 1u : 0u);
	uint64_t value = 0;
	bool seenPoint = false;
	int32_t decimals = 0; // digits after the point
	int digits = 0;
	const auto push = [&value, limit](uint64_t digit)
	{
		if (value > (limit - digit) / 10)
		{
			return false;
		}
		value = value * 10 + digit;
		return true;
	};
	for (; at < text.size(); ++at)
	{
		const char c = text[at];
		if (c == '.' && !seenPoint && digits > 0)
		{
			seenPoint = true;
			continue;
		}
		if (c < '0' || c > '9' || (seenPoint && ++decimals > definition.decimals) ||
			!push(static_cast<uint64_t>(c - '0')))
		{
			return std::nullopt;
		}
		++digits;
	}
	if (digits == 0 || (seenPoint && decimals == 0)) // empty, or a point with nothing after it
	{
		return std::nullopt;
	}
	for (int32_t i = decimals; i < definition.decimals; ++i)
	{
		if (!push(0))
		{
			return std::nullopt;
		}
	}
	return negative ? static_cast<int64_t>(0ull - value) : static_cast<int64_t>(value);
}
