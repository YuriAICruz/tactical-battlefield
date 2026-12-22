#pragma once

// The plain records of an economy. FEconomyState is everything an FEconomy knows: a client stores these records and
// gives them back with FEconomy::Import. No record holds a pointer.

#include <cstdint>
#include <limits>
#include <map>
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
};

/** An amount of one resource. */
struct FQuantity
{
	std::string resource;
	int64_t amount = 0;
};

/** One side of a movement: `amount` is added to the balance of (storage, resource). */
struct FPosting
{
	std::string storage;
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
	std::vector<FPosting> postings;
};

/** The whole state of an economy. */
struct FEconomyState
{
	int64_t tick = 0;
	std::map<std::string, FResourceDef> resources;
	std::map<std::string, FAccount> accounts;
	std::map<std::pair<std::string, std::string>, int64_t> balances; // (storage, resource); zero is not stored
	std::vector<FTransaction> ledger;
};
