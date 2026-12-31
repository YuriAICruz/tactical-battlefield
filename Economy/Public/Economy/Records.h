#pragma once

// The plain records of an economy. FEconomyState is everything an FEconomy knows: a client stores these records and
// gives them back with FEconomy::Import. No record holds a pointer.

#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Economy/EconomyApi.h"

/** Every operation reports one of these; nothing throws. */
enum class EEconomyError : uint8_t
{
	None,
	InvalidArgument,
	DuplicateId,
	UnknownResource,
	UnknownAccount,
	UnknownStorage,
	ResourceInUse,
	ResourceRetired,
	ResourceDisabled,
	BelowMinimum,   // the balance would fall under the resource's minimum ("insufficient funds")
	AboveMaximum,
	Overflow,
	DuplicateRequest, // the request key was used for another request
	CorruptData,      // imported records that contradict each other
	OverCapacity,     // it does not fit in the storage
	NotAllowed,       // a rule forbids it: not transferable, not from this source...
	Frozen,           // the account is frozen in that direction
	LimitExceeded,    // over the account's limit per transaction or per period
};

/** Which movements of an account are blocked. */
enum class EFreeze : uint8_t
{
	None,
	Outgoing,
	Incoming,
	Both,
};

/** How much of one resource an account may send out. Admin changes and moves between its own storages do not count. */
struct FLimit
{
	std::string resource;
	int64_t maxPerTransaction = std::numeric_limits<int64_t>::max();
	int64_t maxPerPeriod = std::numeric_limits<int64_t>::max();
	int64_t period = 0; // ticks; needed when maxPerPeriod is set
};

/** Where something happens, in the client's ids. Empty = nowhere in particular. */
struct FContext
{
	std::string region;
	std::string faction;
	std::string establishment;
};

/** A configured way to earn resources. */
struct FSource
{
	std::string id;
	std::vector<std::string> resources; // empty = any
	int64_t maxPerRequest = std::numeric_limits<int64_t>::max();
};

/** What a storage does with more than it can hold. */
enum class EOverflowPolicy : uint8_t
{
	Refuse,  // nothing moves
	Partial, // what fits moves, the rest stays at the source
	Discard, // all leaves the source, the rest is lost
};

/** A label for the client; the economy never behaves differently because of it. */
enum class EResourceKind : uint8_t
{
	Physical,
	Abstract,
	Collectible,
	Monetary,
};

enum class EOwnerKind : uint8_t
{
	Player,
	Npc,
	Merchant,
	Establishment,
	World,
	System,
};

enum class ETransactionType : uint8_t
{
	Opening, // the amounts an account is created with
	Grant,   // a resource enters the economy
	Consume, // a resource leaves the economy
	Move,    // between two storages of one account
	Transfer, // between two accounts
	Earn,    // from a configured source
	Trade,   // costs and rewards of several resources at once
	Convert, // one resource into another at a configured rate
	Adjust,  // an administrator's correction
	Freeze,  // a change of an account's frozen state; no postings
	Purchase, // goods from a merchant
	Sale,     // goods to a merchant
	Refund,   // part or all of a purchase undone
	Scheduled, // a recurring or delayed movement: income, expense, wage, regeneration
	LoanIssue, // a loan's principal going out
	LoanRepayment,
};

/** Money lent. `principal`, `rateBp` and the terms are set by the client; the rest is kept by the economy. */
struct FLoan
{
	std::string id;
	std::string lender; // storage
	std::string borrower; // storage
	std::string resource;
	int64_t principal = 0;
	int32_t rateBp = 0; // interest per period, rounded up
	int64_t period = 1; // ticks
	int32_t payments = 1; // the principal is due in this many equal parts
	bool compound = false; // interest also on unpaid interest
	int64_t penaltyFlat = 0; // once per period that ends with an installment short
	int32_t penaltyBp = 0; // of the shortfall

	int64_t outstanding = 0; // principal still owed
	int64_t interest = 0; // interest still owed
	int64_t penalty = 0; // penalties still owed
	int64_t repaid = 0; // principal and interest paid so far
	int64_t accrued = 0; // interest charged so far
	int64_t periods = 0; // periods that have ended
	int64_t next = 0; // the tick the current period ends
	uint64_t order = 0;
};

/** What happens to periods that AdvanceTo jumps over. */
enum class EMissedPolicy : uint8_t
{
	RunAll,  // every one, up to maxCatchUp of the latest
	RunOnce, // only the latest
	Skip,    // only one due exactly at the new tick
};

/** What happens when a payment cannot be made in full. */
enum class EUnpaidPolicy : uint8_t
{
	Skip,    // nothing is paid
	Partial, // what there is is paid, the rest forgotten
	Debt,    // what there is is paid, the rest is owed and added to the next time
};

/** A movement that happens by itself as ticks pass. */
struct FSchedule
{
	std::string id;
	std::string from; // storage; empty = new resources (income, regeneration)
	std::string to; // storage; empty = consumed (an expense)
	std::string resource;
	int64_t amount = 0;
	int64_t next = 0; // the tick of the next run
	int64_t every = 0; // 0 = once
	int64_t upTo = std::numeric_limits<int64_t>::max(); // stop filling the destination here
	EMissedPolicy missed = EMissedPolicy::RunAll;
	EUnpaidPolicy unpaid = EUnpaidPolicy::Skip;
	int32_t maxCatchUp = 100; // 1..1000
	bool payPaused = false; // on resume, treat the paused periods as missed instead of dropping them
	bool paused = false;
	int64_t owed = 0;
	uint64_t order = 0; // creation order, set by the economy
};

/** Where a resource may be used; an empty list allows any. */
struct FRestriction
{
	std::vector<std::string> regions;
	std::vector<std::string> factions;
	std::vector<std::string> establishments;
};

/** An amount of one resource. */
struct FQuantity
{
	std::string resource;
	int64_t amount = 0;
};

/** One thing a price asks for, per smallest unit of the item. A dynamic price stays within [min, max]. */
struct FPriceLine
{
	std::string resource;
	int64_t amount = 0;
	int64_t min = 0;
	int64_t max = std::numeric_limits<int64_t>::max();
};

/** What a merchant asks for and offers for one item. */
struct FPrice
{
	std::string merchant; // the storage it sells from
	std::string item;
	std::vector<FPriceLine> buy; // what a customer pays; empty = not sold
	std::vector<FPriceLine> sell; // what a customer gets; empty = not bought
	int32_t stepBp = 0; // change per unit of net demand
	int32_t fluctuationBp = 0; // at most this much, up or down, per period
	int64_t period = 1; // ticks between fluctuations
	bool unlimited = false; // stock comes from the mint and goes to the sink
};

/** Lowers what a customer pays: percentages first, then fixed amounts, never under the price's minimum. */
struct FDiscount
{
	std::string id;
	std::string merchant; // empty = any
	std::string item; // empty = any
	std::string customer; // account; empty = any
	int32_t percentBp = 0;
	std::string resource; // of the fixed amount
	int64_t amount = 0;
	int64_t fromTick = std::numeric_limits<int64_t>::min();
	int64_t toTick = std::numeric_limits<int64_t>::max();
};

/** A tax on purchases (added for the buyer) or sales (taken from the seller), rounded up. */
struct FTax
{
	int32_t rateBp = 0;
	std::string storage; // who gets it
};

/** What a purchase or sale would cost now, in the price's resources. */
struct FPriceQuote
{
	EEconomyError error = EEconomyError::None;
	std::vector<FQuantity> price; // what the merchant gets or pays
	std::vector<FQuantity> tax; // same order; added to a purchase, taken from a sale
};

/** What a movement of one type costs on top, paid by the sender in the resource sent. */
struct FFeeRule
{
	struct FShare
	{
		std::string storage; // who gets it
		int32_t shareBp = 0; // all shares add up to 10000
	};
	ETransactionType type = ETransactionType::Transfer;
	std::string resource;
	int64_t flat = 0;
	int32_t rateBp = 0; // of the amount sent, rounded up
	std::vector<FShare> shares; // empty = the sink; the rounding remainder goes to the first
};

/** One direction of one pair. Amounts are in smallest units: out = in * num / den, rounded down. */
struct FConversion
{
	std::string from;
	std::string to;
	int64_t num = 1;
	int64_t den = 1;
	std::vector<std::string> regions; // empty = anywhere
	std::vector<std::string> establishments; // empty = any or none
};

/** What a resource is. Coins, wood and reputation differ only in these values. */
struct FResourceDef
{
	std::string id; // never changes
	std::string name; // singular display name
	std::string pluralName;
	std::string description;
	std::string icon; // client data id, never interpreted
	std::string category; // free text, usable by rules
	EResourceKind kind = EResourceKind::Abstract;
	int32_t decimals = 0; // 0..9; amounts are in the smallest unit
	int64_t minBalance = 0; // a negative minimum permits negative balances
	int64_t maxBalance = std::numeric_limits<int64_t>::max();
	int64_t weight = 0; // per smallest unit
	int64_t volume = 0; // per smallest unit
	bool transferable = true;
	bool tradable = true;
	bool convertible = true;
	bool enabled = true;
	bool retired = false; // removed; kept so that old records stay readable
	int64_t value = 0; // reference value of one whole unit, 0 = none (conversion needs it)
};

struct FAccount
{
	std::string id;
	EOwnerKind kind = EOwnerKind::Player;
	EFreeze freeze = EFreeze::None;
	std::vector<FLimit> limits;
};

/** A place an account keeps resources in. Every account has one with its own id. */
struct FStorage
{
	std::string id;
	std::string account;
	std::map<std::string, int64_t> maxByResource;
	std::map<std::string, int64_t> maxByCategory; // all resources of a category together
	int64_t maxWeight = std::numeric_limits<int64_t>::max();
	int64_t maxVolume = std::numeric_limits<int64_t>::max();
	EOverflowPolicy overflow = EOverflowPolicy::Refuse;
};

struct FStorageUsage
{
	int64_t weight = 0;
	int64_t volume = 0;
};

/** One side of a movement: `amount` is added to the balance of (storage, resource). */
struct FPosting
{
	std::string storage;
	std::string account; // who owns the storage
	std::string resource;
	int64_t amount = 0;
};

/** One ledger record. Never changed after it is written. */
struct FTransaction
{
	int64_t id = 0; // 1, 2, 3...
	ETransactionType type = ETransactionType::Grant;
	int64_t tick = 0; // simulation time
	std::string requestKey; // empty = none
	uint64_t requestHash = 0; // of what was asked, to tell a repeat from another use of the key
	std::vector<FPosting> postings;
	std::string account; // the subject of a record without postings (a freeze)
	std::string actor; // who did it, for administrative records
	std::string reason;
	EFreeze freeze = EFreeze::None; // the new state, for a Freeze record
	std::string merchant; // Purchase, Sale, Refund: the merchant's storage
	std::string item;
	int64_t quantity = 0; // of the item
	int64_t reference = 0; // Refund: the purchase it undoes
	uint64_t hash = 0; // of this record and the one before it, to detect damage
};

/** One line of a cost: a quantity, or a share of what the storage holds. Set exactly one of the two. */
struct FCost
{
	std::string resource;
	int64_t amount = 0;
	int32_t percentBp = 0; // basis points of the balance before the exchange, rounded up (100% = 10000)
	bool keep = false; // must still be held after paying; not taken, and never met in part
};

/** One requirement: any one of the options satisfies it, and an option needs all its lines. */
struct FNeed
{
	std::vector<std::vector<FCost>> options;
	int32_t choice = -1; // the option to use; -1 = the first that can be paid
};

/** Costs and rewards applied together. */
struct FExchange
{
	std::string storage; // who pays and receives
	std::string counterparty; // empty: costs are consumed and rewards are new
	std::vector<FNeed> needs; // all of them
	std::vector<FQuantity> rewards;
	bool partial = false; // apply each line as far as it can be instead of refusing
	std::string requestKey;
	FContext context; // for restricted resources
};

struct FHistoryFilter
{
	std::string account; // empty = every account
	std::optional<ETransactionType> type;
	int64_t fromTick = std::numeric_limits<int64_t>::min(); // both ends included
	int64_t toTick = std::numeric_limits<int64_t>::max();
	int64_t afterId = 0; // for paging: only records after this one
	size_t limit = static_cast<size_t>(-1);
};

/** The whole state of an economy. */
struct FEconomyState
{
	static constexpr int32_t kVersion = 1;
	int32_t version = kVersion;
	int64_t tick = 0;
	std::map<std::string, FLoan> loans;
	std::map<std::string, FResourceDef> resources;
	std::map<std::string, FAccount> accounts;
	std::map<std::string, FStorage> storages;
	std::map<std::string, FSource> sources;
	std::map<std::pair<ETransactionType, std::string>, FFeeRule> fees; // (type, resource)
	std::map<std::pair<std::string, std::string>, FConversion> conversions; // (from, to)
	std::map<std::pair<std::string, std::string>, FPrice> prices; // (merchant, item)
	std::map<std::pair<std::string, std::string>, int64_t> demand; // (merchant, item): bought minus sold
	std::map<std::string, FDiscount> discounts;
	std::map<ETransactionType, FTax> taxes; // Purchase and Sale
	uint64_t marketSeed = 0;
	std::map<std::string, FSchedule> schedules;
	uint64_t nextScheduleOrder = 0;
	std::map<std::string, FRestriction> restrictions; // by resource
	std::map<std::pair<std::string, std::string>, int64_t> unavailable; // (resource, region): until this tick
	std::map<std::pair<std::string, std::string>, int64_t> balances; // (storage, resource); zero is not stored
	std::vector<FTransaction> ledger;
};
