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

inline constexpr uint64_t kHashStart = 14695981039346656037ull; // FNV-1a 64

inline uint64_t Hash(uint64_t hash, uint64_t value)
{
	for (int i = 0; i < 8; ++i)
	{
		hash = (hash ^ ((value >> (i * 8)) & 0xffu)) * 1099511628211ull;
	}
	return hash;
}

inline uint64_t Hash(uint64_t hash, const std::string& text)
{
	hash = Hash(hash, static_cast<uint64_t>(text.size())); // so that "ab","c" differs from "a","bc"
	for (const char c : text)
	{
		hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
	}
	return hash;
}

/** a + b, kept inside int64. */
inline int64_t AddSaturated(int64_t a, int64_t b)
{
	if (b > 0 && a > std::numeric_limits<int64_t>::max() - b)
	{
		return std::numeric_limits<int64_t>::max();
	}
	if (b < 0 && a < std::numeric_limits<int64_t>::min() - b)
	{
		return std::numeric_limits<int64_t>::min();
	}
	return a + b;
}

/** a * b for a, b >= 0, kept inside int64. */
inline int64_t MulSaturated(int64_t a, int64_t b)
{
	return b != 0 && a > std::numeric_limits<int64_t>::max() / b ? std::numeric_limits<int64_t>::max() : a * b;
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
