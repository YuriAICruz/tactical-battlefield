// Detecting damaged records: the ledger's hash chain and the checks an import must pass. The hash catches accidents;
// it does not protect against someone who edits a save on purpose.

#include "Economy/Economy.h"

#include <iterator>
#include <map>
#include <utility>

#include "Economy/Util.h"

uint64_t FEconomy::RecordHash(const FTransaction& transaction, uint64_t previous)
{
	using EconomyUtil::Hash;
	uint64_t hash = Hash(previous, static_cast<uint64_t>(transaction.id));
	hash = Hash(hash, static_cast<uint64_t>(transaction.type));
	hash = Hash(hash, static_cast<uint64_t>(transaction.tick));
	hash = Hash(Hash(hash, transaction.requestKey), transaction.requestHash);
	hash = Hash(hash, static_cast<uint64_t>(transaction.postings.size()));
	for (const FPosting& posting : transaction.postings)
	{
		hash = Hash(Hash(Hash(hash, posting.storage), posting.account), posting.resource);
		hash = Hash(hash, static_cast<uint64_t>(posting.amount));
	}
	hash = Hash(Hash(Hash(hash, transaction.account), transaction.actor), transaction.reason);
	hash = Hash(hash, static_cast<uint64_t>(transaction.freeze));
	hash = Hash(Hash(hash, transaction.merchant), transaction.item);
	hash = Hash(hash, static_cast<uint64_t>(transaction.quantity));
	return Hash(hash, static_cast<uint64_t>(transaction.reference));
}

bool FEconomy::IsConsistent(const FEconomyState& state)
{
	if (state.version != FEconomyState::kVersion)
	{
		return false;
	}
	const auto resource = [&state](const std::string& id) { return state.resources.count(id) != 0; };
	const auto storage = [&state](const std::string& id) { return state.storages.count(id) != 0; };
	for (const auto& [id, definition] : state.resources)
	{
		if (definition.id != id || definition.decimals < 0 || definition.decimals > 9 || definition.weight < 0 ||
			definition.volume < 0)
		{
			return false;
		}
	}
	for (const auto& [id, account] : state.accounts)
	{
		if (account.id != id)
		{
			return false;
		}
	}
	for (const auto& [id, held] : state.storages)
	{
		if (held.id != id || state.accounts.count(held.account) == 0)
		{
			return false;
		}
	}

	// The ledger is the truth: ids in order, time never back, the chain whole, and balances its sum.
	std::map<std::pair<std::string, std::string>, int64_t> balances;
	uint64_t previous = EconomyUtil::kHashStart;
	int64_t tick = 0;
	for (size_t i = 0; i < state.ledger.size(); ++i)
	{
		const FTransaction& transaction = state.ledger[i];
		if (transaction.id != static_cast<int64_t>(i) + 1 || transaction.tick < tick ||
			transaction.tick > state.tick || transaction.hash != RecordHash(transaction, previous))
		{
			return false;
		}
		previous = transaction.hash;
		tick = transaction.tick;
		std::map<std::string, int64_t> sums;
		for (const FPosting& posting : transaction.postings)
		{
			const auto owner = state.storages.find(posting.storage);
			if (owner == state.storages.end() || owner->second.account != posting.account ||
				!resource(posting.resource))
			{
				return false;
			}
			int64_t& balance = balances[{posting.storage, posting.resource}];
			int64_t& sum = sums[posting.resource];
			if (!EconomyUtil::AddChecked(balance, posting.amount, balance) ||
				!EconomyUtil::AddChecked(sum, posting.amount, sum))
			{
				return false;
			}
		}
		for (const auto& [id, sum] : sums)
		{
			if (sum != 0)
			{
				return false;
			}
		}
	}
	for (auto it = balances.begin(); it != balances.end();)
	{
		it = it->second == 0 ? balances.erase(it) : std::next(it);
	}
	if (balances != state.balances)
	{
		return false;
	}

	for (const auto& [key, rule] : state.fees)
	{
		if (!resource(key.second))
		{
			return false;
		}
		for (const FFeeRule::FShare& share : rule.shares)
		{
			if (!storage(share.storage))
			{
				return false;
			}
		}
	}
	for (const auto& [key, conversion] : state.conversions)
	{
		if (!resource(key.first) || !resource(key.second) || !IsFairRate(state.resources.at(key.first),
				state.resources.at(key.second), conversion.num, conversion.den))
		{
			return false;
		}
	}
	for (const auto& [key, price] : state.prices)
	{
		if (!storage(key.first) || !resource(key.second) || price.period <= 0)
		{
			return false;
		}
	}
	for (const auto& [type, tax] : state.taxes)
	{
		if (!storage(tax.storage))
		{
			return false;
		}
	}
	for (const auto& [id, schedule] : state.schedules)
	{
		if (!resource(schedule.resource) || (!schedule.from.empty() && !storage(schedule.from)) ||
			(!schedule.to.empty() && !storage(schedule.to)) || schedule.every < 0 || schedule.next < 0 ||
			schedule.maxCatchUp < 1 || schedule.maxCatchUp > 1000)
		{
			return false;
		}
	}
	for (const auto& [id, loan] : state.loans)
	{
		if (!resource(loan.resource) || !storage(loan.lender) || !storage(loan.borrower) || loan.period <= 0 ||
			loan.payments < 1 || loan.outstanding < 0 || loan.interest < 0 || loan.penalty < 0 || loan.principal <= 0 ||
			loan.rateBp < 0 || loan.rateBp > 10000 || loan.penaltyBp < 0 || loan.penaltyBp > 10000 ||
			loan.penaltyFlat < 0 || loan.repaid < 0 || loan.accrued < 0 || loan.periods < 0)
		{
			return false;
		}
	}
	return true;
}
