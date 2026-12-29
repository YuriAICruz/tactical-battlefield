// Freezes, limits, fees, corrections and conversion.

#include "Economy/Economy.h"

#include <algorithm>
#include <limits>

#include "Economy/Math.h"
#include "Economy/Util.h"

namespace
{
/** What sending `amount` costs under the rule; nullopt when it does not fit. */
std::optional<int64_t> FeeFor(const FFeeRule& rule, int64_t amount)
{
	// The percentage part is at most the amount itself, so it always fits.
	int64_t fee = EconomyMath::MulDiv(amount, rule.rateBp, EconomyMath::kBasisPoints, true).value_or(amount);
	if (!EconomyUtil::AddChecked(fee, rule.flat, fee))
	{
		return std::nullopt;
	}
	return fee;
}
}

int64_t FEconomy::MostSendableLocked(ETransactionType type, const std::string& resource, int64_t available) const
{
	const auto found = mState.fees.find({type, resource});
	if (found == mState.fees.end() || available <= 0)
	{
		return std::max<int64_t>(available, 0);
	}
	// Amount plus fee only grows with the amount.
	int64_t low = 0;
	int64_t high = available;
	while (low < high)
	{
		const int64_t middle = high - (high - low) / 2;
		const std::optional<int64_t> fee = FeeFor(found->second, middle);
		if (fee && *fee <= available - middle)
		{
			low = middle;
		}
		else
		{
			high = middle - 1;
		}
	}
	return low;
}

FEconomyResult FEconomy::SetFrozen(const std::string& account, EFreeze freeze, const std::string& actor,
	const std::string& reason, const std::string& requestKey)
{
	if (actor.empty() || reason.empty() || EconomyUtil::IsSystemId(account))
	{
		return {EEconomyError::InvalidArgument};
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(ETransactionType::Freeze));
		hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, account), static_cast<uint64_t>(freeze));
		if (const auto replay = ReplayLocked(requestKey, hash))
		{
			return *replay;
		}
		const auto found = mState.accounts.find(account);
		if (found == mState.accounts.end())
		{
			return {EEconomyError::UnknownAccount};
		}
		found->second.freeze = freeze;
		FTransaction transaction;
		transaction.type = ETransactionType::Freeze;
		transaction.requestKey = requestKey;
		transaction.requestHash = hash;
		transaction.account = account;
		transaction.actor = actor;
		transaction.reason = reason;
		transaction.freeze = freeze;
		result = AppendLocked(std::move(transaction));
	}
	Notify(result);
	return result;
}

EEconomyError FEconomy::SetLimits(const std::string& account, const std::vector<FLimit>& limits)
{
	for (const FLimit& limit : limits)
	{
		if (limit.maxPerTransaction < 0 || limit.maxPerPeriod < 0 || limit.period < 0 ||
			(limit.period == 0 && limit.maxPerPeriod != std::numeric_limits<int64_t>::max()))
		{
			return EEconomyError::InvalidArgument;
		}
	}
	std::lock_guard<std::mutex> lock(mMutex);
	const auto found = mState.accounts.find(account);
	if (found == mState.accounts.end() || EconomyUtil::IsSystemId(account))
	{
		return EEconomyError::UnknownAccount;
	}
	for (const FLimit& limit : limits)
	{
		if (mState.resources.count(limit.resource) == 0)
		{
			return EEconomyError::UnknownResource;
		}
	}
	found->second.limits = limits;
	return EEconomyError::None;
}

EEconomyError FEconomy::SetFee(const FFeeRule& rule)
{
	if (rule.type == ETransactionType::Move || rule.type == ETransactionType::Adjust ||
		rule.type == ETransactionType::Freeze || rule.type == ETransactionType::Opening || rule.flat < 0 ||
		rule.rateBp < 0 || rule.rateBp > EconomyMath::kBasisPoints)
	{
		return EEconomyError::InvalidArgument;
	}
	int64_t shares = 0;
	for (const FFeeRule::FShare& share : rule.shares)
	{
		if (share.shareBp < 0 || share.shareBp > EconomyMath::kBasisPoints)
		{
			return EEconomyError::InvalidArgument;
		}
		shares += share.shareBp;
	}
	if (!rule.shares.empty() && shares != EconomyMath::kBasisPoints)
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.resources.count(rule.resource) == 0)
	{
		return EEconomyError::UnknownResource;
	}
	for (const FFeeRule::FShare& share : rule.shares)
	{
		if (mState.storages.count(share.storage) == 0)
		{
			return EEconomyError::UnknownAccount;
		}
	}
	if (rule.flat == 0 && rule.rateBp == 0)
	{
		mState.fees.erase({rule.type, rule.resource});
	}
	else
	{
		mState.fees[{rule.type, rule.resource}] = rule;
	}
	return EEconomyError::None;
}

EEconomyError FEconomy::AddFeesLocked(FTransaction& transaction, const std::string& payer) const
{
	if (mState.fees.empty() || EconomyUtil::IsSystemId(payer))
	{
		return EEconomyError::None;
	}
	std::map<std::string, int64_t> sent; // resource -> what leaves the payer
	std::string account;
	for (const FPosting& posting : transaction.postings)
	{
		if (posting.storage == payer && posting.amount < 0)
		{
			account = posting.account;
			int64_t& total = sent[posting.resource];
			total = EconomyUtil::AddSaturated(total, -(posting.amount + 1));
			total = EconomyUtil::AddSaturated(total, 1);
		}
	}
	for (const auto& [resource, amount] : sent)
	{
		const auto found = mState.fees.find({transaction.type, resource});
		if (found == mState.fees.end())
		{
			continue;
		}
		const FFeeRule& rule = found->second;
		const std::optional<int64_t> charged = FeeFor(rule, amount);
		if (!charged)
		{
			return EEconomyError::Overflow;
		}
		const int64_t fee = *charged;
		transaction.postings.push_back({payer, account, resource, -fee});
		if (rule.shares.empty())
		{
			transaction.postings.push_back({EconomyAccounts::kSink, EconomyAccounts::kSink, resource, fee});
			continue;
		}
		std::vector<int64_t> parts;
		int64_t rest = fee;
		for (const FFeeRule::FShare& share : rule.shares)
		{
			parts.push_back(EconomyMath::MulDiv(fee, share.shareBp, EconomyMath::kBasisPoints).value_or(0));
			rest -= parts.back();
		}
		parts[0] += rest;
		for (size_t i = 0; i < parts.size(); ++i)
		{
			if (parts[i] != 0)
			{
				const std::string& to = rule.shares[i].storage;
				transaction.postings.push_back({to, mState.storages.at(to).account, resource, parts[i]});
			}
		}
	}
	return EEconomyError::None;
}

FEconomyResult FEconomy::Adjust(const std::string& storage, const std::vector<FQuantity>& amounts,
	const std::string& actor, const std::string& reason, const std::string& requestKey)
{
	if (actor.empty() || reason.empty() || amounts.empty() || EconomyUtil::IsSystemId(storage))
	{
		return {EEconomyError::InvalidArgument};
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(ETransactionType::Adjust));
		hash = EconomyUtil::Hash(hash, storage);
		for (const FQuantity& quantity : amounts)
		{
			hash = EconomyUtil::Hash(EconomyUtil::Hash(hash, quantity.resource),
				static_cast<uint64_t>(quantity.amount));
		}
		if (const auto replay = ReplayLocked(requestKey, hash))
		{
			return *replay;
		}
		const auto found = mState.storages.find(storage);
		if (found == mState.storages.end())
		{
			return {EEconomyError::UnknownAccount};
		}
		FTransaction transaction;
		transaction.type = ETransactionType::Adjust;
		transaction.requestKey = requestKey;
		transaction.requestHash = hash;
		transaction.actor = actor;
		transaction.reason = reason;
		for (const FQuantity& quantity : amounts)
		{
			if (quantity.amount == 0 || quantity.amount == std::numeric_limits<int64_t>::min())
			{
				return {EEconomyError::InvalidArgument};
			}
			transaction.postings.push_back({storage, found->second.account, quantity.resource, quantity.amount});
			transaction.postings.push_back(
				{EconomyAccounts::kAdmin, EconomyAccounts::kAdmin, quantity.resource, -quantity.amount});
		}
		EnsureSystemAccountLocked(EconomyAccounts::kAdmin);
		result = PostLocked(std::move(transaction));
	}
	Notify(result);
	return result;
}

bool FEconomy::IsFairRate(const FResourceDef& from, const FResourceDef& to, int64_t num, int64_t den)
{
	constexpr int64_t kLargest = 1000000000; // keeps both products below within 128 bits
	if (num <= 0 || den <= 0 || num > kLargest || den > kLargest || from.value <= 0 || to.value <= 0 ||
		from.value > kLargest || to.value > kLargest)
	{
		return false;
	}
	const auto unit = [](int32_t decimals)
	{
		uint64_t out = 1;
		for (int32_t i = 0; i < decimals; ++i)
		{
			out *= 10;
		}
		return out;
	};
	// Value given per unit taken <= value taken: num/den * value(to)/10^to <= value(from)/10^from.
	const EconomyMath::FWide given =
		EconomyMath::Multiply(static_cast<uint64_t>(num * to.value), unit(from.decimals));
	const EconomyMath::FWide taken =
		EconomyMath::Multiply(static_cast<uint64_t>(den * from.value), unit(to.decimals));
	return !EconomyMath::Greater(given, taken);
}

EEconomyError FEconomy::SetConversion(const FConversion& conversion)
{
	if (conversion.from == conversion.to)
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	const auto from = mState.resources.find(conversion.from);
	const auto to = mState.resources.find(conversion.to);
	if (from == mState.resources.end() || to == mState.resources.end() || from->second.retired ||
		to->second.retired)
	{
		return EEconomyError::UnknownResource;
	}
	if (!from->second.convertible || !to->second.convertible ||
		!IsFairRate(from->second, to->second, conversion.num, conversion.den))
	{
		return EEconomyError::NotAllowed;
	}
	mState.conversions[{conversion.from, conversion.to}] = conversion;
	return EEconomyError::None;
}

EEconomyError FEconomy::RemoveConversion(const std::string& from, const std::string& to)
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.conversions.erase({from, to}) != 0 ? EEconomyError::None : EEconomyError::InvalidArgument;
}

FEconomyResult FEconomy::Convert(const std::string& storage, const std::string& from, const std::string& to,
	int64_t amount, const FContext& context, const std::string& requestKey)
{
	if (amount <= 0 || EconomyUtil::IsSystemId(storage))
	{
		return {EEconomyError::InvalidArgument};
	}
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(ETransactionType::Convert));
		hash = EconomyUtil::Hash(EconomyUtil::Hash(EconomyUtil::Hash(hash, storage), from), to);
		hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(amount));
		if (const auto replay = ReplayLocked(requestKey, hash))
		{
			return *replay;
		}
		const auto found = mState.storages.find(storage);
		if (found == mState.storages.end())
		{
			return {EEconomyError::UnknownAccount};
		}
		const auto rate = mState.conversions.find({from, to});
		if (rate == mState.conversions.end())
		{
			return {EEconomyError::NotAllowed};
		}
		const FConversion& conversion = rate->second;
		const auto allows = [](const std::vector<std::string>& list, const std::string& id)
		{
			return list.empty() || std::find(list.begin(), list.end(), id) != list.end();
		};
		if (!mState.resources.at(from).convertible || !mState.resources.at(to).convertible ||
			!allows(conversion.regions, context.region) || !allows(conversion.establishments, context.establishment) ||
			!IsAllowedLocked(from, context) || !IsAllowedLocked(to, context))
		{
			return {EEconomyError::NotAllowed};
		}
		const std::optional<int64_t> out = EconomyMath::MulDiv(amount, conversion.num, conversion.den);
		if (!out)
		{
			return {EEconomyError::Overflow};
		}
		if (*out == 0)
		{
			return {EEconomyError::InvalidArgument}; // not enough for one unit
		}
		// Only what buys that many; never more than `amount`.
		const int64_t used = EconomyMath::MulDiv(*out, conversion.den, conversion.num, true).value_or(amount);
		FTransaction transaction;
		transaction.type = ETransactionType::Convert;
		transaction.requestKey = requestKey;
		transaction.requestHash = hash;
		const std::string& account = found->second.account;
		const std::string exchange = EconomyAccounts::kExchange;
		transaction.postings = {{storage, account, from, -used}, {exchange, exchange, from, used},
			{exchange, exchange, to, -*out}, {storage, account, to, *out}};
		EnsureSystemAccountLocked(EconomyAccounts::kExchange);
		if (const EEconomyError error = AddFeesLocked(transaction, storage); error != EEconomyError::None)
		{
			return {error};
		}
		result = PostLocked(std::move(transaction));
		if (result && used < amount)
		{
			result.left = {{from, amount - used}};
		}
	}
	Notify(result);
	return result;
}
