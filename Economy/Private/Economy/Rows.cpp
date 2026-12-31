// Records as text rows. Each record type lists its fields once (Fields), used for both writing and reading. A field is
// stored as "<length>:<text>", so no character needs escaping.

#include "Economy/Rows.h"

#include <algorithm>
#include <charconv>
#include <type_traits>

namespace
{
struct FWriter
{
	static constexpr bool kReading = false;
	std::string out;

	void Text(const std::string& text) { out += std::to_string(text.size()) + ':' + text; }
};

struct FReader
{
	static constexpr bool kReading = true;
	const std::string& in;
	size_t at = 0;
	bool ok = true;

	std::string Text()
	{
		const size_t colon = in.find(':', at);
		size_t size = 0;
		if (!ok || colon == std::string::npos || colon == at || // a length needs digits
			std::from_chars(in.data() + at, in.data() + colon, size).ptr != in.data() + colon ||
			size > in.size() - colon - 1)
		{
			ok = false;
			return {};
		}
		at = colon + 1 + size;
		return in.substr(colon + 1, size);
	}

	template <typename T> void Number(T& value)
	{
		const std::string text = Text();
		const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
		ok = ok && parsed.ec == std::errc() && parsed.ptr == text.data() + text.size();
	}
};

template <typename T> struct TIsVector : std::false_type
{
};
template <typename T> struct TIsVector<std::vector<T>> : std::true_type
{
};

// Field() handles one value; Fields() lists a record's members.
template <typename A, typename T> void Field(A& archive, T& value);

template <typename A> void Fields(A& a, FResourceDef& v)
{
	Field(a, v.id), Field(a, v.name), Field(a, v.pluralName), Field(a, v.description), Field(a, v.icon);
	Field(a, v.category), Field(a, v.kind), Field(a, v.decimals), Field(a, v.minBalance), Field(a, v.maxBalance);
	Field(a, v.weight), Field(a, v.volume), Field(a, v.transferable), Field(a, v.tradable), Field(a, v.convertible);
	Field(a, v.enabled), Field(a, v.retired), Field(a, v.value);
}
template <typename A> void Fields(A& a, FLimit& v)
{
	Field(a, v.resource), Field(a, v.maxPerTransaction), Field(a, v.maxPerPeriod), Field(a, v.period);
}
template <typename A> void Fields(A& a, FAccount& v)
{
	Field(a, v.id), Field(a, v.kind), Field(a, v.freeze), Field(a, v.limits);
}
template <typename A> void Fields(A& a, FStorage& v)
{
	Field(a, v.id), Field(a, v.account), Field(a, v.maxByResource), Field(a, v.maxByCategory), Field(a, v.maxWeight);
	Field(a, v.maxVolume), Field(a, v.overflow);
}
template <typename A> void Fields(A& a, FSource& v)
{
	Field(a, v.id), Field(a, v.resources), Field(a, v.maxPerRequest);
}
template <typename A> void Fields(A& a, FPosting& v)
{
	Field(a, v.storage), Field(a, v.account), Field(a, v.resource), Field(a, v.amount);
}
template <typename A> void Fields(A& a, FTransaction& v)
{
	Field(a, v.id), Field(a, v.type), Field(a, v.tick), Field(a, v.requestKey), Field(a, v.requestHash);
	Field(a, v.postings), Field(a, v.account), Field(a, v.actor), Field(a, v.reason), Field(a, v.freeze);
	Field(a, v.merchant), Field(a, v.item), Field(a, v.quantity), Field(a, v.reference), Field(a, v.hash);
}
template <typename A> void Fields(A& a, FFeeRule::FShare& v)
{
	Field(a, v.storage), Field(a, v.shareBp);
}
template <typename A> void Fields(A& a, FFeeRule& v)
{
	Field(a, v.type), Field(a, v.resource), Field(a, v.flat), Field(a, v.rateBp), Field(a, v.shares);
}
template <typename A> void Fields(A& a, FConversion& v)
{
	Field(a, v.from), Field(a, v.to), Field(a, v.num), Field(a, v.den), Field(a, v.regions);
	Field(a, v.establishments);
}
template <typename A> void Fields(A& a, FPriceLine& v)
{
	Field(a, v.resource), Field(a, v.amount), Field(a, v.min), Field(a, v.max);
}
template <typename A> void Fields(A& a, FPrice& v)
{
	Field(a, v.merchant), Field(a, v.item), Field(a, v.buy), Field(a, v.sell), Field(a, v.stepBp);
	Field(a, v.fluctuationBp), Field(a, v.period), Field(a, v.unlimited);
}
template <typename A> void Fields(A& a, FDiscount& v)
{
	Field(a, v.id), Field(a, v.merchant), Field(a, v.item), Field(a, v.customer), Field(a, v.percentBp);
	Field(a, v.resource), Field(a, v.amount), Field(a, v.fromTick), Field(a, v.toTick);
}
template <typename A> void Fields(A& a, FTax& v)
{
	Field(a, v.rateBp), Field(a, v.storage);
}
template <typename A> void Fields(A& a, FSchedule& v)
{
	Field(a, v.id), Field(a, v.from), Field(a, v.to), Field(a, v.resource), Field(a, v.amount), Field(a, v.next);
	Field(a, v.every), Field(a, v.upTo), Field(a, v.missed), Field(a, v.unpaid), Field(a, v.maxCatchUp);
	Field(a, v.payPaused), Field(a, v.paused), Field(a, v.owed), Field(a, v.order);
}
template <typename A> void Fields(A& a, FLoan& v)
{
	Field(a, v.id), Field(a, v.lender), Field(a, v.borrower), Field(a, v.resource), Field(a, v.principal);
	Field(a, v.rateBp), Field(a, v.period), Field(a, v.payments), Field(a, v.compound), Field(a, v.penaltyFlat);
	Field(a, v.penaltyBp), Field(a, v.outstanding), Field(a, v.interest), Field(a, v.penalty), Field(a, v.repaid);
	Field(a, v.accrued), Field(a, v.periods), Field(a, v.next), Field(a, v.order);
}
template <typename A> void Fields(A& a, FRestriction& v)
{
	Field(a, v.regions), Field(a, v.factions), Field(a, v.establishments);
}

template <typename A, typename T> void Field(A& archive, T& value)
{
	if constexpr (std::is_same_v<T, std::string>)
	{
		if constexpr (A::kReading)
		{
			value = archive.Text();
		}
		else
		{
			archive.Text(value);
		}
	}
	else if constexpr (std::is_enum_v<T> || std::is_same_v<T, bool>)
	{
		int32_t number = static_cast<int32_t>(value);
		Field(archive, number);
		value = static_cast<T>(number);
	}
	else if constexpr (std::is_integral_v<T>)
	{
		if constexpr (A::kReading)
		{
			archive.Number(value);
		}
		else
		{
			archive.Text(std::to_string(value));
		}
	}
	else if constexpr (TIsVector<T>::value || std::is_same_v<T, std::map<std::string, int64_t>>)
	{
		uint64_t count = value.size();
		Field(archive, count);
		if constexpr (!A::kReading)
		{
			for (auto& element : value)
			{
				if constexpr (TIsVector<T>::value)
				{
					Field(archive, element);
				}
				else
				{
					std::string key = element.first;
					Field(archive, key), Field(archive, element.second);
				}
			}
		}
		else
		{
			value.clear();
			for (uint64_t i = 0; i < count && archive.ok; ++i)
			{
				if constexpr (TIsVector<T>::value)
				{
					value.emplace_back();
					Field(archive, value.back());
				}
				else
				{
					std::string key;
					Field(archive, key);
					Field(archive, value[key]);
				}
			}
		}
	}
	else
	{
		Fields(archive, value);
	}
}

template <typename T> std::string Encode(const T& record)
{
	FWriter writer;
	T copy = record; // Field() takes one signature for both directions
	Field(writer, copy);
	return writer.out;
}

template <typename T> bool Decode(const std::string& data, T& record)
{
	FReader reader{data};
	Field(reader, record);
	return reader.ok && reader.at == data.size();
}

std::string Join(const std::string& a, const std::string& b)
{
	return a + '|' + b; // ids never contain '|'
}

bool Split(const std::string& key, std::string& a, std::string& b)
{
	const size_t bar = key.find('|');
	if (bar == std::string::npos)
	{
		return false;
	}
	a = key.substr(0, bar);
	b = key.substr(bar + 1);
	return true;
}
}

std::vector<FEconomyRow> EconomyRows::Write(const FEconomyState& state, int64_t afterId)
{
	std::vector<FEconomyRow> rows;
	const auto add = [&rows](const char* kind, const std::string& key, const auto& record)
	{
		rows.push_back({kind, key, Encode(record)});
	};
	add("meta", "version", state.version);
	add("meta", "tick", state.tick);
	add("meta", "seed", state.marketSeed);
	add("meta", "order", state.nextScheduleOrder);
	for (const auto& [id, record] : state.resources)
	{
		add("resource", id, record);
	}
	for (const auto& [id, record] : state.accounts)
	{
		add("account", id, record);
	}
	for (const auto& [id, record] : state.storages)
	{
		add("storage", id, record);
	}
	for (const auto& [id, record] : state.sources)
	{
		add("source", id, record);
	}
	for (const auto& [key, amount] : state.balances)
	{
		add("balance", Join(key.first, key.second), amount);
	}
	for (const auto& [key, record] : state.fees)
	{
		add("fee", Join(std::to_string(static_cast<int>(key.first)), key.second), record);
	}
	for (const auto& [key, record] : state.conversions)
	{
		add("conversion", Join(key.first, key.second), record);
	}
	for (const auto& [key, record] : state.prices)
	{
		add("price", Join(key.first, key.second), record);
	}
	for (const auto& [key, amount] : state.demand)
	{
		add("demand", Join(key.first, key.second), amount);
	}
	for (const auto& [id, record] : state.discounts)
	{
		add("discount", id, record);
	}
	for (const auto& [type, record] : state.taxes)
	{
		add("tax", std::to_string(static_cast<int>(type)), record);
	}
	for (const auto& [id, record] : state.schedules)
	{
		add("schedule", id, record);
	}
	for (const auto& [id, record] : state.loans)
	{
		add("loan", id, record);
	}
	for (const auto& [id, record] : state.restrictions)
	{
		add("restriction", id, record);
	}
	for (const auto& [key, until] : state.unavailable)
	{
		add("unavailable", Join(key.first, key.second), until);
	}
	for (const FTransaction& transaction : state.ledger) // by id: the ledger may be only the newer part
	{
		if (transaction.id > afterId)
		{
			add("transaction", std::to_string(transaction.id), transaction);
		}
	}
	return rows;
}

std::optional<FEconomyState> EconomyRows::Read(const std::vector<FEconomyRow>& rows)
{
	FEconomyState state;
	state.version = 0; // must be in the rows
	for (const FEconomyRow& row : rows)
	{
		const std::string& kind = row.kind;
		const std::string& key = row.key;
		std::string first;
		std::string second;
		const bool pair = Split(key, first, second);
		bool ok = false;
		const auto byId = [&](auto& records) { ok = Decode(row.data, records[key]); };
		const auto byPair = [&](auto& records) { ok = pair && Decode(row.data, records[{first, second}]); };
		if (kind == "meta")
		{
			ok = (key == "version" && Decode(row.data, state.version)) ||
				(key == "tick" && Decode(row.data, state.tick)) ||
				(key == "seed" && Decode(row.data, state.marketSeed)) ||
				(key == "order" && Decode(row.data, state.nextScheduleOrder));
		}
		else if (kind == "resource")
		{
			byId(state.resources);
		}
		else if (kind == "account")
		{
			byId(state.accounts);
		}
		else if (kind == "storage")
		{
			byId(state.storages);
		}
		else if (kind == "source")
		{
			byId(state.sources);
		}
		else if (kind == "balance")
		{
			byPair(state.balances);
		}
		else if (kind == "conversion")
		{
			byPair(state.conversions);
		}
		else if (kind == "price")
		{
			byPair(state.prices);
		}
		else if (kind == "demand")
		{
			byPair(state.demand);
		}
		else if (kind == "unavailable")
		{
			byPair(state.unavailable);
		}
		else if (kind == "discount")
		{
			byId(state.discounts);
		}
		else if (kind == "schedule")
		{
			byId(state.schedules);
		}
		else if (kind == "loan")
		{
			byId(state.loans);
		}
		else if (kind == "restriction")
		{
			byId(state.restrictions);
		}
		else if (kind == "fee")
		{
			FFeeRule rule;
			ok = Decode(row.data, rule);
			state.fees[{rule.type, rule.resource}] = rule;
		}
		else if (kind == "tax")
		{
			int32_t type = 0;
			const auto parsed = std::from_chars(key.data(), key.data() + key.size(), type);
			ok = parsed.ec == std::errc() && Decode(row.data, state.taxes[static_cast<ETransactionType>(type)]);
		}
		else if (kind == "transaction")
		{
			state.ledger.emplace_back();
			ok = Decode(row.data, state.ledger.back());
		}
		if (!ok)
		{
			return std::nullopt;
		}
	}
	// A store returns rows in any order.
	std::sort(state.ledger.begin(), state.ledger.end(),
		[](const FTransaction& a, const FTransaction& b) { return a.id < b.id; });
	return state;
}
