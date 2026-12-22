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
#include <vector>

#include "Economy/Records.h"

/** The system accounts every economy has. */
namespace EconomyAccounts
{
constexpr const char* kMint = "@mint"; // where resources come from
constexpr const char* kSink = "@sink"; // where consumed resources go
}

/** What a movement returns. */
struct FEconomyResult
{
	EEconomyError error = EEconomyError::None;
	int64_t transactionId = 0; // 0 when nothing was recorded
	bool replayed = false; // the request key had already been applied; nothing changed this time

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

	// Movements. `requestKey`, when given, makes a repeated call do nothing and return the first result.
	/** Resources enter the economy (a reward, production). */
	FEconomyResult Grant(const std::string& account, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});
	/** Resources leave the economy (a cost, consumption). */
	FEconomyResult Consume(const std::string& account, const std::vector<FQuantity>& amounts,
		const std::string& requestKey = {});

	// Time
	int64_t GetTick() const;

	/** The singular name for an amount of exactly one whole unit, else the plural. */
	static std::string NameFor(const FResourceDef& definition, int64_t amount);

	// Amount text, in the resource's decimals.
	static std::string FormatAmount(const FResourceDef& definition, int64_t amount);
	/** nullopt when the text is not a number, has too many decimals or does not fit. */
	static std::optional<int64_t> ParseAmount(const FResourceDef& definition, const std::string& text);

	// Records
	FEconomyState Export() const;
	/** Replaces everything. CorruptData, with nothing changed, when the ledger ids are not 1, 2, 3... */
	EEconomyError Import(const FEconomyState& state);

private:
	struct FRequest
	{
		ETransactionType type = ETransactionType::Grant;
		std::string requestKey;
		std::vector<FPosting> postings;
	};

	void CreateSystemAccounts();
	bool IsUsedLocked(const std::string& resource) const;
	int64_t StorageBalanceLocked(const std::string& storage, const std::string& resource) const;
	/** Checks the whole request and then applies it. The caller holds the lock. */
	FEconomyResult PostLocked(const FRequest& request);
	/** Fills `changes` with the net change of each (storage, resource). */
	EEconomyError CheckLocked(const std::vector<FPosting>& postings,
		std::map<std::pair<std::string, std::string>, int64_t>& changes) const;
	FEconomyResult MoveSystem(ETransactionType type, const std::string& from, const std::string& to,
		const std::string& client, const std::vector<FQuantity>& amounts, const std::string& requestKey);
	FEconomyResult MoveLocked(ETransactionType type, const std::string& from, const std::string& to,
		const std::vector<FQuantity>& amounts, const std::string& requestKey);
	void Notify(const FEconomyResult& result);

	mutable std::mutex mMutex;
	FEconomyState mState;
	std::map<std::string, int64_t> mRequests; // request key -> transaction id
};

#ifdef _MSC_VER
#pragma warning(pop)
#endif
