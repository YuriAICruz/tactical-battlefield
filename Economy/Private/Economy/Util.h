#pragma once

// Small checks shared by the economy sources.

#include <cstdint>
#include <limits>
#include <string>

namespace EconomyUtil
{
constexpr int32_t kMaxDecimals = 9;
constexpr size_t kMaxIdLength = 64;

/** Letters, digits, '_', '-', '.', ':'; 1 to 64 characters. System ids ('@') are not valid client ids. */
inline bool IsValidId(const std::string& id)
{
	if (id.empty() || id.size() > kMaxIdLength)
	{
		return false;
	}
	for (const char c : id)
	{
		const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
			c == '-' || c == '.' || c == ':';
		if (!ok)
		{
			return false;
		}
	}
	return true;
}

inline bool IsSystemId(const std::string& id)
{
	return !id.empty() && id[0] == '@';
}

/** a + b into out; false (out untouched) when it does not fit. */
inline bool AddChecked(int64_t a, int64_t b, int64_t& out)
{
	if ((b > 0 && a > std::numeric_limits<int64_t>::max() - b) ||
		(b < 0 && a < std::numeric_limits<int64_t>::min() - b))
	{
		return false;
	}
	out = a + b;
	return true;
}
}
