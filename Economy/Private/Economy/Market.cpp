// Merchants: prices that follow demand and time, discounts, taxes, purchases, sales and refunds.

#include "Economy/Economy.h"

#include <algorithm>
#include <limits>

#include "Economy/Math.h"
#include "Economy/Util.h"

namespace
{
constexpr int64_t kLargest = std::numeric_limits<int64_t>::max();

/** With demand pricing each unit is priced on its own, so one trade moves at most this many. */
constexpr int64_t kMaxSteppedQuantity = 100000;

/** amount * bp / 10000, staying at the largest value instead of overflowing. */
int64_t Scale(int64_t amount, int64_t bp, bool roundUp = true)
{
	return EconomyMath::MulDiv(amount, bp, EconomyMath::kBasisPoints, roundUp).value_or(kLargest);
}

/** One unit's price: base, moved by demand, then by this period's noise, clamped. Purchases round up, sales down. */
int64_t UnitPrice(const FPrice& price, const FPriceLine& line, int64_t demand, int64_t tick, uint64_t seed,
	bool buying)
{
	int64_t factor = EconomyMath::kBasisPoints;
	if (price.stepBp != 0)
	{
		const int64_t change = EconomyUtil::MulSaturated(demand < 0 ? -(demand + 1) + 1 : demand, price.stepBp);
		factor = demand < 0 ? std::max<int64_t>(factor - change, 0) : EconomyUtil::AddSaturated(factor, change);
	}
	int64_t unit = Scale(line.amount, factor, buying);
	if (price.fluctuationBp != 0)
	{
		uint64_t noise = EconomyUtil::Hash(EconomyUtil::Hash(seed, price.merchant), price.item);
		noise = EconomyUtil::Hash(EconomyUtil::Hash(noise, line.resource), static_cast<uint64_t>(tick / price.period));
		noise ^= noise >> 33; // FNV's low bits follow the input too closely
		noise *= 0xff51afd7ed558ccdULL;
		noise ^= noise >> 33;
		const int64_t span = 2 * static_cast<int64_t>(price.fluctuationBp) + 1;
		const int64_t offset = static_cast<int64_t>(noise % static_cast<uint64_t>(span)) - price.fluctuationBp;
		unit = Scale(unit, EconomyMath::kBasisPoints + offset, buying);
	}
	return std::max(line.min, std::min(line.max, unit));
}
}

/** The price of `quantity` units of one line. Buying walks up the demand steps from `demand`; selling walks down the
 * same steps, so returning goods never earns more than they cost. A merchant also never pays more for a unit than it
 * asks for it. nullopt on overflow. */
static std::optional<int64_t> LineTotal(const FPrice& price, const FPriceLine& line, bool buying, int64_t demand,
	int64_t quantity, int64_t tick, uint64_t seed)
{
	const FPriceLine* paidBack = nullptr;
	if (buying)
	{
		for (const FPriceLine& other : price.sell)
		{
			paidBack = other.resource == line.resource ? &other : paidBack;
		}
	}
	const auto unit = [&](int64_t level)
	{
		const int64_t asked = UnitPrice(price, line, level, tick, seed, buying);
		return paidBack == nullptr ? asked
								   : std::max(asked, UnitPrice(price, *paidBack, level, tick, seed, false));
	};
	if (price.stepBp == 0)
	{
		const int64_t each = unit(0);
		return each != 0 && quantity > kLargest / each ? std::nullopt : std::optional<int64_t>(each * quantity);
	}
	int64_t total = 0;
	for (int64_t i = 0; i < quantity; ++i)
	{
		const int64_t level = buying ? EconomyUtil::AddSaturated(demand, i)
									 : std::max(demand, std::numeric_limits<int64_t>::min() + i + 1) - i - 1;
		if (!EconomyUtil::AddChecked(total, unit(level), total))
		{
			return std::nullopt;
		}
	}
	return total;
}

EEconomyError FEconomy::SetPrice(const FPrice& price)
{
	if (price.stepBp < 0 || price.fluctuationBp < 0 || price.fluctuationBp >= EconomyMath::kBasisPoints ||
		price.period <= 0 || (price.buy.empty() && price.sell.empty()) || EconomyUtil::IsSystemId(price.merchant))
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (mState.storages.count(price.merchant) == 0)
	{
		return EEconomyError::UnknownAccount;
	}
	const auto item = mState.resources.find(price.item);
	if (item == mState.resources.end() || item->second.retired)
	{
		return EEconomyError::UnknownResource;
	}
	if (!item->second.tradable)
	{
		return EEconomyError::NotAllowed;
	}
	for (const std::vector<FPriceLine>* lines : {&price.buy, &price.sell})
	{
		for (size_t i = 0; i < lines->size(); ++i)
		{
			const FPriceLine& line = (*lines)[i];
			if (line.amount < 0 || line.min < 0 || line.max < line.min || line.resource == price.item)
			{
				return EEconomyError::InvalidArgument;
			}
			for (size_t j = 0; j < i; ++j)
			{
				if ((*lines)[j].resource == line.resource)
				{
					return EEconomyError::InvalidArgument;
				}
			}
			const auto resource = mState.resources.find(line.resource);
			if (resource == mState.resources.end() || resource->second.retired)
			{
				return EEconomyError::UnknownResource;
			}
			if (!resource->second.tradable)
			{
				return EEconomyError::NotAllowed;
			}
		}
	}
	mState.prices[{price.merchant, price.item}] = price;
	return EEconomyError::None;
}

EEconomyError FEconomy::RemovePrice(const std::string& merchant, const std::string& item)
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.prices.erase({merchant, item}) != 0 ? EEconomyError::None : EEconomyError::InvalidArgument;
}

EEconomyError FEconomy::SetDiscount(const FDiscount& discount)
{
	if (!EconomyUtil::IsValidId(discount.id) || discount.percentBp < 0 ||
		discount.percentBp > EconomyMath::kBasisPoints || discount.amount < 0)
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (discount.amount != 0 && mState.resources.count(discount.resource) == 0)
	{
		return EEconomyError::UnknownResource;
	}
	mState.discounts[discount.id] = discount;
	return EEconomyError::None;
}

EEconomyError FEconomy::RemoveDiscount(const std::string& id)
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mState.discounts.erase(id) != 0 ? EEconomyError::None : EEconomyError::InvalidArgument;
}

EEconomyError FEconomy::SetTax(ETransactionType type, const FTax& tax)
{
	if ((type != ETransactionType::Purchase && type != ETransactionType::Sale) || tax.rateBp < 0 ||
		tax.rateBp > EconomyMath::kBasisPoints)
	{
		return EEconomyError::InvalidArgument;
	}
	std::lock_guard<std::mutex> lock(mMutex);
	if (tax.rateBp == 0)
	{
		mState.taxes.erase(type);
		return EEconomyError::None;
	}
	if (mState.storages.count(tax.storage) == 0)
	{
		return EEconomyError::UnknownAccount;
	}
	mState.taxes[type] = tax;
	return EEconomyError::None;
}

void FEconomy::SetMarketSeed(uint64_t seed)
{
	std::lock_guard<std::mutex> lock(mMutex);
	mState.marketSeed = seed;
}

FPriceQuote FEconomy::QuoteLocked(bool buying, const std::string& customer, const std::string& merchant,
	const std::string& item, int64_t quantity) const
{
	FPriceQuote quote;
	const auto storage = mState.storages.find(customer);
	if (storage == mState.storages.end() || mState.storages.count(merchant) == 0)
	{
		quote.error = EEconomyError::UnknownAccount;
		return quote;
	}
	if (quantity <= 0)
	{
		quote.error = EEconomyError::InvalidArgument;
		return quote;
	}
	const auto found = mState.prices.find({merchant, item});
	const auto goods = mState.resources.find(item);
	if (found == mState.prices.end() || goods == mState.resources.end() || !goods->second.tradable ||
		(buying ? found->second.buy : found->second.sell).empty())
	{
		quote.error = EEconomyError::NotAllowed;
		return quote;
	}
	const FPrice& price = found->second;
	if (price.stepBp != 0 && quantity > kMaxSteppedQuantity)
	{
		quote.error = EEconomyError::InvalidArgument;
		return quote;
	}
	const auto demand = mState.demand.find({merchant, item});
	const auto tax = mState.taxes.find(buying ? ETransactionType::Purchase : ETransactionType::Sale);
	for (const FPriceLine& line : buying ? price.buy : price.sell)
	{
		const std::optional<int64_t> listed = LineTotal(price, line, buying,
			demand == mState.demand.end() ? 0 : demand->second, quantity, mState.tick, mState.marketSeed);
		if (!listed)
		{
			quote.error = EEconomyError::Overflow;
			return quote;
		}
		int64_t total = *listed;
		if (buying)
		{
			int64_t percent = 0;
			int64_t fixed = 0;
			for (const auto& [id, discount] : mState.discounts)
			{
				if ((!discount.merchant.empty() && discount.merchant != merchant) ||
					(!discount.item.empty() && discount.item != item) ||
					(!discount.customer.empty() && discount.customer != storage->second.account) ||
					mState.tick < discount.fromTick || mState.tick > discount.toTick)
				{
					continue;
				}
				percent = std::min<int64_t>(percent + discount.percentBp, EconomyMath::kBasisPoints);
				if (discount.resource == line.resource)
				{
					fixed = EconomyUtil::AddSaturated(fixed, discount.amount);
				}
			}
			// The discount is rounded down, so the price never drops below the exact one.
			const int64_t off =
				EconomyMath::MulDiv(total, percent, EconomyMath::kBasisPoints).value_or(0);
			int64_t floor = std::min(total, EconomyUtil::MulSaturated(line.min, quantity));
			// Nor below what selling them straight back would pay, or a discount would make money from nothing.
			const int64_t after = EconomyUtil::AddSaturated(
				demand == mState.demand.end() ? 0 : demand->second, quantity);
			for (const FPriceLine& other : price.sell)
			{
				if (total - off - fixed < total && other.resource == line.resource) // only a discount can go below it
				{
					const std::optional<int64_t> back =
						LineTotal(price, other, false, after, quantity, mState.tick, mState.marketSeed);
					floor = std::max(floor, std::min(total, back.value_or(total)));
				}
			}
			total = std::max(floor, std::max<int64_t>(total - off - fixed, 0));
		}
		quote.price.push_back({line.resource, total});
		quote.tax.push_back({line.resource, tax == mState.taxes.end() ? 0 : Scale(total, tax->second.rateBp)});
	}
	return quote;
}

FPriceQuote FEconomy::QuotePurchase(const std::string& customer, const std::string& merchant, const std::string& item,
	int64_t quantity) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return QuoteLocked(true, customer, merchant, item, quantity);
}

FPriceQuote FEconomy::QuoteSale(const std::string& customer, const std::string& merchant, const std::string& item,
	int64_t quantity) const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return QuoteLocked(false, customer, merchant, item, quantity);
}

FEconomyResult FEconomy::TradeLocked(bool buying, const std::string& customer, const std::string& merchant,
	const std::string& item, int64_t quantity, const std::string& requestKey, const FContext& context)
{
	const ETransactionType type = buying ? ETransactionType::Purchase : ETransactionType::Sale;
	uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(type));
	hash = EconomyUtil::Hash(EconomyUtil::Hash(EconomyUtil::Hash(hash, customer), merchant), item);
	hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(quantity));
	if (const auto replay = ReplayLocked(requestKey, hash))
	{
		return *replay; // the price is not part of the request: a repeat never charges again
	}
	const FPriceQuote quote = QuoteLocked(buying, customer, merchant, item, quantity);
	if (quote.error != EEconomyError::None)
	{
		return {quote.error};
	}
	if (!IsAllowedLocked(item, context) || std::any_of(quote.price.begin(), quote.price.end(),
			[this, &context](const FQuantity& line) { return !IsAllowedLocked(line.resource, context); }))
	{
		return {EEconomyError::NotAllowed};
	}
	const std::string& account = mState.storages.at(customer).account;
	const std::string& seller = mState.storages.at(merchant).account;
	if (account == seller || EconomyUtil::IsSystemId(account))
	{
		return {EEconomyError::InvalidArgument};
	}
	FTransaction transaction;
	transaction.type = type;
	transaction.requestKey = requestKey;
	transaction.requestHash = hash;
	transaction.merchant = merchant;
	transaction.item = item;
	transaction.quantity = quantity;
	const auto add = [this, &transaction](const std::string& storage, const std::string& resource, int64_t amount)
	{
		if (amount != 0)
		{
			transaction.postings.push_back({storage, mState.storages.at(storage).account, resource, amount});
		}
	};
	const auto tax = mState.taxes.find(type);
	for (size_t i = 0; i < quote.price.size(); ++i)
	{
		const std::string& resource = quote.price[i].resource;
		const int64_t price = quote.price[i].amount;
		const int64_t levy = quote.tax[i].amount;
		int64_t total = price;
		if (buying)
		{
			if (!EconomyUtil::AddChecked(price, levy, total))
			{
				return {EEconomyError::Overflow};
			}
			add(customer, resource, -total);
			add(merchant, resource, price);
		}
		else
		{
			add(merchant, resource, -price);
			add(customer, resource, price - levy);
		}
		if (levy != 0)
		{
			add(tax->second.storage, resource, levy);
		}
	}
	const bool unlimited = mState.prices.at({merchant, item}).unlimited;
	if (buying)
	{
		add(unlimited ? EconomyAccounts::kMint : merchant, item, -quantity);
		add(customer, item, quantity);
	}
	else
	{
		add(customer, item, -quantity);
		add(unlimited ? EconomyAccounts::kSink : merchant, item, quantity);
	}
	if (const EEconomyError error = AddFeesLocked(transaction, customer); error != EEconomyError::None)
	{
		return {error};
	}
	FEconomyResult result = PostLocked(std::move(transaction));
	if (result)
	{
		int64_t& demand = mState.demand[{merchant, item}];
		demand = buying ? EconomyUtil::AddSaturated(demand, quantity)
						: std::max(demand, std::numeric_limits<int64_t>::min() + quantity) - quantity;
	}
	return result;
}

FEconomyResult FEconomy::RefundLocked(int64_t purchaseId, int64_t quantity, const std::string& requestKey)
{
	uint64_t hash = EconomyUtil::Hash(EconomyUtil::kHashStart, static_cast<uint64_t>(ETransactionType::Refund));
	hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(purchaseId));
	hash = EconomyUtil::Hash(hash, static_cast<uint64_t>(quantity));
	if (const auto replay = ReplayLocked(requestKey, hash))
	{
		return *replay;
	}
	if (purchaseId <= 0 || static_cast<uint64_t>(purchaseId) > mState.ledger.size() || quantity <= 0)
	{
		return {EEconomyError::InvalidArgument};
	}
	const FTransaction& purchase = mState.ledger[static_cast<size_t>(purchaseId - 1)];
	if (purchase.type != ETransactionType::Purchase)
	{
		return {EEconomyError::NotAllowed};
	}
	// The customer is who received the item.
	std::string customer;
	for (const FPosting& posting : purchase.postings)
	{
		if (posting.resource == purchase.item && posting.amount > 0)
		{
			customer = posting.storage;
		}
	}
	const auto owner = mState.storages.find(customer);
	if (owner == mState.storages.end())
	{
		return {EEconomyError::CorruptData};
	}
	const std::string account = owner->second.account;
	const auto refunded = mRefunded.find(purchaseId);
	const int64_t done = refunded == mRefunded.end() ? 0 : refunded->second;
	if (quantity > purchase.quantity - done)
	{
		return {EEconomyError::NotAllowed};
	}
	FTransaction transaction;
	transaction.type = ETransactionType::Refund;
	transaction.requestKey = requestKey;
	transaction.requestHash = hash;
	transaction.merchant = purchase.merchant;
	transaction.item = purchase.item;
	transaction.quantity = quantity;
	transaction.reference = purchaseId;
	// Shares are cumulative, so partial refunds add up to the whole exactly. The customer gets back what the others
	// return, which keeps every resource's sum at 0 whatever the rounding.
	const auto share = [&purchase, done, quantity](int64_t amount)
	{
		const int64_t whole = amount < 0 ? -amount : amount;
		const int64_t before = EconomyMath::MulDiv(whole, done, purchase.quantity).value_or(0);
		const int64_t after = EconomyMath::MulDiv(whole, done + quantity, purchase.quantity).value_or(0);
		return amount < 0 ? before - after : after - before;
	};
	std::map<std::string, int64_t> back;
	for (const FPosting& posting : purchase.postings)
	{
		if (posting.storage != customer)
		{
			const int64_t amount = -share(posting.amount);
			if (amount != 0)
			{
				transaction.postings.push_back({posting.storage, posting.account, posting.resource, amount});
				back[posting.resource] -= amount;
			}
		}
	}
	for (const auto& [resource, amount] : back)
	{
		if (amount != 0)
		{
			transaction.postings.push_back({customer, account, resource, amount});
		}
	}
	if (transaction.postings.empty())
	{
		return {EEconomyError::NotAllowed};
	}
	const std::pair<std::string, std::string> goods{purchase.merchant, purchase.item};
	FEconomyResult result = PostLocked(std::move(transaction)); // `purchase` may move here
	if (result)
	{
		int64_t& demand = mState.demand[goods];
		demand = std::max(demand, std::numeric_limits<int64_t>::min() + quantity) - quantity;
	}
	return result;
}

FEconomyResult FEconomy::Purchase(const std::string& customer, const std::string& merchant, const std::string& item,
	int64_t quantity, const std::string& requestKey, const FContext& context)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		result = TradeLocked(true, customer, merchant, item, quantity, requestKey, context);
	}
	Notify(result);
	return result;
}

FEconomyResult FEconomy::Sell(const std::string& customer, const std::string& merchant, const std::string& item,
	int64_t quantity, const std::string& requestKey, const FContext& context)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		result = TradeLocked(false, customer, merchant, item, quantity, requestKey, context);
	}
	Notify(result);
	return result;
}

FEconomyResult FEconomy::Refund(int64_t purchaseId, int64_t quantity, const std::string& requestKey)
{
	FEconomyResult result;
	{
		std::lock_guard<std::mutex> lock(mMutex);
		result = RefundLocked(purchaseId, quantity, requestKey);
	}
	Notify(result);
	return result;
}
