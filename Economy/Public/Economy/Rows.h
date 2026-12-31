#pragma once

// The state of an economy as text rows, so that a client can store it in any table store without knowing the record
// types. Each row is identified by (kind, key). Ledger rows ("transaction") never change once written; every other
// row is replaced when its record changes, and disappears when the record is removed.

#include <optional>
#include <string>
#include <vector>

#include "Economy/Records.h"

struct FEconomyRow
{
	std::string kind;
	std::string key;
	std::string data;
};

namespace EconomyRows
{
/** Every row of the state. Ledger rows before `afterId` (up to and including it) are left out. */
ECONOMY_API std::vector<FEconomyRow> Write(const FEconomyState& state, int64_t afterId = 0);
/** nullopt when a row cannot be read. FEconomy::Import then checks that the records fit together. */
ECONOMY_API std::optional<FEconomyState> Read(const std::vector<FEconomyRow>& rows);
}
