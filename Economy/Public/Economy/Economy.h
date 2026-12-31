#pragma once

// FEconomy: generic resources, the accounts that hold them and a ledger of every movement. It has no built-in
// resource and no game rule. All methods are safe to call from several threads; queries return copies.
//
// Every movement is a list of postings applied by one function: all of them or none. For each resource the sum of all
// balances is always 0, because resources enter and leave through system accounts (ids starting with '@').

#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "Economy/Records.h"

/** The system accounts every economy has. */
namespace EconomyAccounts
{
constexpr const char* kMint = "@mint"; // where resources come from
constexpr const char* kSink = "@sink"; // where consumed resources go
constexpr const char* kAdmin = "@admin"; // the other side of corrections; appears when first used
constexpr const char* kExchange = "@exchange"; // the other side of conversions; appears when first used
}

/** What a movement returns. */
struct FEconomyResult
{
	EEconomyError error = EEconomyError::None;
	int64_t transactionId = 0; // 0 when nothing was recorded
	bool replayed = false; // the request key had already been applied; nothing changed this time
	std::vector<FQuantity> left; // what a full storage did not take

	explicit operator bool() const { return error == EEconomyError::None; }
};

#ifdef _MSC_VER
#pragma warning(push)
// STL members of an exported class: client and DLL are built with the same compiler and runtime.
#pragma warning(disable : 4251)
#endif

class ECONOMY_API FEconomy
{
public:
	FEconomy();
	FEconomy(const FEconomy&) = delete;
	FEconomy& operator=(const FEconomy&) = delete;

	/** Fires after a movement is recorded, with no lock held. Set it before other threads use the economy. */
	std::function<void(const FTransaction&)> OnTransaction;

	// Resource definitions. Ids are letters, digits, '_', '-', '.', ':' and never start with '@'.
	EEconomyError RegisterResource(const FResourceDef& definition);
	/** Replaces the settings of a resource, except `enabled` (see SetResourceEnabled). Its decimals cannot change once
	 * it has been used. */
	EEconomyError UpdateResource(const FResourceDef& definition);
	/** Retires a resource nobody holds. The id cannot be registered again. */
	EEconomyError RemoveResource(const std::string& id);
	EEconomyError SetResourceEnabled(const std::string& id, bool enabled);
	std::optional<FResourceDef> FindResource(const std::string& id) const;
	std::vector<FResourceDef> GetResources() const; // without retired ones, by id

	// Accounts
	EEconomyError CreateAccount(const std::string& id, EOwnerKind kind, const std::vector<FQuantity>& opening = {});
	std::optional<FAccount> FindAccount(const std::string& id) const;
	std::vector<FAccount> GetAccounts() const; // system accounts included, by id
	/** 0 for a resource never held, or an unknown account or resource. */
	int64_t GetBalance(const std::string& account, const std::string& resource) const;
	/** Every resource the account holds (non-zero). */
	std::vector<FQuantity> GetBalances(const std::string& account) const;

	// Storages. An account's balance is the sum of its storages.
	EEconomyError CreateStorage(const FStorage& storage);
	/** Replaces the limits and policy. The owner cannot change. */
	EEconomyError UpdateStorage(const FStorage& storage);
	std::optional<FStorage> FindStorage(const std::string& id) const;
	std::vector<FStorage> GetStorages(const std::string& account) const; // by id, the default one included
	int64_t GetStorageBalance(const std::string& storage, const std::string& resource) const;
	FStorageUsage GetStorageUsage(const std::string& storage) const;

	// Movements. A storage id names one side; an account id names its default storage. `requestKey`, when given, makes
	// a repeated call do nothing and return the first result.
	/** Resources enter the economy (a reward, production). */
	FEconomyResult Grant(const std::string& storage, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});
	/** Resources leave the economy (a cost, consumption). */
	FEconomyResult Consume(const std::string& storage, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});
	/** Between two storages of the same account. */
	FEconomyResult Move(const std::string& from, const std::string& to, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});

	/** Between two accounts; the resources must be transferable. */
	FEconomyResult Transfer(const std::string& from, const std::string& to, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {}, const FContext& context = {});

	EEconomyError RegisterSource(const FSource& source);
	/** Like Grant, limited to what the configured source allows. */
	FEconomyResult Earn(const std::string& storage, const std::string& source, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});

	/** Several costs and rewards as one record: all of them, or (when partial) as much of each cost as possible, with
	 * every reward cut to the paid share of the least paid cost resource, rounded down. What was not paid or given, and
	 * what a refusal for lack of resources is missing, is listed in `left`. */
	FEconomyResult Exchange(const FExchange& request);

	// Controls. Frozen state changes and corrections need who and why, and are recorded.
	FEconomyResult SetFrozen(const std::string& account, EFreeze freeze, const std::string& actor,
		const std::string& reason, const std::string& requestKey = {});
	/** Replaces the account's limits. */
	EEconomyError SetLimits(const std::string& account, const std::vector<FLimit>& limits);
	/** Replaces the rule of its (type, resource); no flat amount and no rate removes it. Fees apply to what leaves a
	 * client's storage in a Transfer, Trade, Convert or Consume, each type with its own rule. */
	EEconomyError SetFee(const FFeeRule& rule);
	/** Positive amounts are added, negative ones taken. It ignores freezes and limits, not minimums or capacity. The
	 * client decides who may call it: `actor` is recorded, not checked. */
	FEconomyResult Adjust(const std::string& storage, const std::vector<FQuantity>& amounts, const std::string& actor,
		const std::string& reason, const std::string& requestKey = {});

	// Conversion
	/** Adds or replaces one direction of a pair. NotAllowed when it would give more value than it takes. */
	EEconomyError SetConversion(const FConversion& conversion);
	EEconomyError RemoveConversion(const std::string& from, const std::string& to);
	/** Converts up to `amount`: only what buys whole units of the target is taken. */
	FEconomyResult Convert(const std::string& storage, const std::string& from, const std::string& to, int64_t amount,
		const FContext& context = {}, const std::string& requestKey = {});

	// Merchants. An item is a tradable resource; a merchant is any account, named by the storage it sells from.
	/** Adds or replaces what `price.merchant` asks and offers for `price.item`. Demand is kept. */
	EEconomyError SetPrice(const FPrice& price);
	EEconomyError RemovePrice(const std::string& merchant, const std::string& item);
	EEconomyError SetDiscount(const FDiscount& discount);
	EEconomyError RemoveDiscount(const std::string& id);
	/** For Purchase or Sale; a rate of 0 removes it. */
	EEconomyError SetTax(ETransactionType type, const FTax& tax);
	/** Fluctuations depend only on this seed, the price and the tick. */
	void SetMarketSeed(uint64_t seed);
	FPriceQuote QuotePurchase(const std::string& customer, const std::string& merchant, const std::string& item,
		int64_t quantity) const;
	FPriceQuote QuoteSale(const std::string& customer, const std::string& merchant, const std::string& item,
		int64_t quantity) const;
	FEconomyResult Purchase(const std::string& customer, const std::string& merchant, const std::string& item,
		int64_t quantity, const std::string& requestKey = {}, const FContext& context = {});
	FEconomyResult Sell(const std::string& customer, const std::string& merchant, const std::string& item,
		int64_t quantity, const std::string& requestKey = {}, const FContext& context = {});
	/** Returns `quantity` of a purchase's items for the same share of what was paid, tax and fee included. */
	FEconomyResult Refund(int64_t purchaseId, int64_t quantity, const std::string& requestKey = {});

	// History: copies, oldest first.
	std::vector<FTransaction> GetHistory(const FHistoryFilter& filter = {}) const;

	// Time
	int64_t GetTick() const;
	/** The simulation time new records are stamped with. It never goes back. Runs every schedule due up to it, in
	 * tick order and then creation order. */
	EEconomyError AdvanceTo(int64_t tick);

	// Schedules: income, expenses, wages and, with `upTo`, regeneration.
	EEconomyError AddSchedule(const FSchedule& schedule);
	/** New terms for a schedule that runs: its next tick, its pause, its place in the order and, while it still keeps
	 * debts, what it owes all stay. InvalidArgument for an id that does not run. */
	EEconomyError ReplaceSchedule(const FSchedule& schedule);
	EEconomyError CancelSchedule(const std::string& id);
	EEconomyError PauseSchedule(const std::string& id);
	EEconomyError ResumeSchedule(const std::string& id);
	std::optional<FSchedule> FindSchedule(const std::string& id) const;

	// Loans. Interest and penalties are added as AdvanceTo passes each period's end.
	/** Moves the whole principal from lender to borrower, or nothing. */
	FEconomyResult CreateLoan(const FLoan& loan, const std::string& requestKey = {});
	/** Pays penalties, then interest, then principal. More than is owed is refused. */
	FEconomyResult Repay(const std::string& loanId, int64_t amount, const std::string& requestKey = {});
	std::optional<FLoan> FindLoan(const std::string& id) const;

	// Where resources may be used. It binds Transfer, Exchange, Purchase, Sell and Convert, not rewards, costs,
	// corrections or schedules.
	/** An empty restriction removes it. */
	EEconomyError SetRestriction(const std::string& resource, const FRestriction& restriction);
	/** Unavailable until `untilTick` in `region` (empty = everywhere). */
	EEconomyError SetUnavailable(const std::string& resource, const std::string& region = {},
		int64_t untilTick = std::numeric_limits<int64_t>::max());
	EEconomyError RestoreAvailability(const std::string& resource, const std::string& region = {});
	bool IsAllowed(const std::string& resource, const FContext& context) const;

	/** The singular name for an amount of exactly one whole unit, else the plural. */
	static std::string NameFor(const FResourceDef& definition, int64_t amount);

	// Amount text, in the resource's decimals.
	static std::string FormatAmount(const FResourceDef& definition, int64_t amount);
	/** nullopt when the text is not a number, has too many decimals or does not fit. */
	static std::optional<int64_t> ParseAmount(const FResourceDef& definition, const std::string& text);

	// Records
	/** A copy of everything. With `afterId`, its ledger holds only the records after that id, so a store that already
	 * has the earlier ones does not copy them again; Import refuses such a part. */
	FEconomyState Export(int64_t afterId = 0) const;
	/** Replaces everything. CorruptData, with nothing changed, for records that contradict each other: an unknown
	 * version, a broken hash chain, balances that are not the sum of the ledger, or a reference to nothing. */
	EEconomyError Import(const FEconomyState& state);

private:
	using FChanges = std::map<std::pair<std::string, std::string>, int64_t>; // (storage or account, resource)

	void CreateSystemAccounts();
	void IndexHistoryLocked(size_t index);
	FEconomyResult ExchangeLocked(const FExchange& request);
	FPriceQuote QuoteLocked(bool buying, const std::string& customer, const std::string& merchant,
		const std::string& item, int64_t quantity) const;
	FEconomyResult TradeLocked(bool buying, const std::string& customer, const std::string& merchant,
		const std::string& item, int64_t quantity, const std::string& requestKey, const FContext& context);
	bool IsAllowedLocked(const std::string& resource, const FContext& context) const;
	/** One run of a schedule; adds what it recorded to `results`. */
	void RunScheduleLocked(FSchedule& schedule, std::vector<FEconomyResult>& results);
	FEconomyResult RefundLocked(int64_t purchaseId, int64_t quantity, const std::string& requestKey);
	int64_t CostLocked(const std::string& storage, const FCost& cost) const;
	/** How much can still be taken from the storage without breaking a minimum. */
	int64_t SpendableLocked(const std::string& storage, const std::string& account, const std::string& resource,
		const FChanges& pending) const;
	void RebuildIndexesLocked();
	bool IsUsedLocked(const std::string& resource) const;
	int64_t StorageBalanceLocked(const std::string& storage, const std::string& resource) const;
	int64_t AccountBalanceLocked(const std::string& account, const std::string& resource) const;
	/** How many more units of `resource` the storage takes once `pending` has happened. */
	int64_t RoomLocked(const std::string& storage, const std::string& resource, const FChanges& pending) const;
	EEconomyError CheckCapacityLocked(const FChanges& changes) const;
	/** The first result when the key was already used (or DuplicateRequest when it was used for something else). */
	std::optional<FEconomyResult> ReplayLocked(const std::string& requestKey, uint64_t requestHash) const;
	/** Checks the whole transaction and then applies and records it. The caller holds the lock. */
	FEconomyResult PostLocked(FTransaction transaction);
	/** Fills `changes` with the net change of each (storage, resource). */
	EEconomyError CheckLocked(ETransactionType type, const std::vector<FPosting>& postings, FChanges& changes) const;
	/** Gives the record its id and tick and writes it. */
	FEconomyResult AppendLocked(FTransaction transaction);
	/** The most that can be sent when the fee for sending it also comes out of `available`. */
	int64_t MostSendableLocked(ETransactionType type, const std::string& resource, int64_t available) const;
	/** Whether a schedule's terms name things that exist. */
	EEconomyError CheckScheduleLocked(const FSchedule& schedule) const;
	/** Adds the fee postings for what `payer` sends out. */
	EEconomyError AddFeesLocked(FTransaction& transaction, const std::string& payer) const;
	/** What the account has sent out in the current window of `period` ticks, for the period limits. */
	int64_t SentInPeriodLocked(const std::string& account, const std::string& resource, int64_t period) const;
	void EnsureSystemAccountLocked(const char* id);
	static bool IsFairRate(const FResourceDef& from, const FResourceDef& to, int64_t num, int64_t den);
	FEconomyResult MoveSystem(ETransactionType type, const std::string& from, const std::string& to,
		const std::string& client, const std::vector<FQuantity>& amounts, const std::string& requestKey);
	FEconomyResult MoveLocked(ETransactionType type, const std::string& from, const std::string& to,
		const std::vector<FQuantity>& amounts, const std::string& requestKey, const std::string& item = {});
	/** The end of one period of a loan. */
	void AccrueLocked(FLoan& loan);
	static uint64_t RecordHash(const FTransaction& transaction, uint64_t previous);
	static bool IsConsistent(const FEconomyState& state);
	void Notify(const FEconomyResult& result);

	mutable std::mutex mMutex;
	mutable FEconomyState mState; // Export() sets the older history aside while it copies, under the lock
	std::map<std::string, int64_t> mRequests; // request key -> transaction id
	std::map<std::string, std::vector<size_t>> mHistory; // account -> ledger positions
	std::map<int64_t, int64_t> mRefunded; // purchase id -> quantity already refunded
	std::map<std::string, std::vector<std::string>> mAccountStorages; // storages beyond the default one
	struct FSentWindow
	{
		int64_t start = std::numeric_limits<int64_t>::min();
		size_t seen = 0; // records of the account already counted
		int64_t total = 0;
	};
	mutable std::map<std::tuple<std::string, std::string, int64_t>, FSentWindow> mSent; // a cache over the ledger
};

#ifdef _MSC_VER
#pragma warning(pop)
#endif
