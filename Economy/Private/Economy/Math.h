#pragma once

// Integer math for rates and prices: a * b / c without overflowing on the way, the same on every compiler.

#include <cstdint>
#include <limits>
#include <optional>

namespace EconomyMath
{
struct FWide // unsigned 128 bit
{
	uint64_t high = 0;
	uint64_t low = 0;
};

inline FWide Multiply(uint64_t a, uint64_t b)
{
	const uint64_t aLow = a & 0xffffffffu, aHigh = a >> 32, bLow = b & 0xffffffffu, bHigh = b >> 32;
	const uint64_t lowLow = aLow * bLow;
	const uint64_t highLow = aHigh * bLow;
	const uint64_t lowHigh = aLow * bHigh;
	const uint64_t middle = (lowLow >> 32) + (highLow & 0xffffffffu) + (lowHigh & 0xffffffffu);
	return {aHigh * bHigh + (highLow >> 32) + (lowHigh >> 32) + (middle >> 32),
		(middle << 32) | (lowLow & 0xffffffffu)};
}

inline bool Greater(const FWide& a, const FWide& b)
{
	return a.high != b.high ? a.high > b.high : a.low > b.low;
}

/** a * b / c, rounded down or up. nullopt for a negative input, c == 0 or a result over int64. */
inline std::optional<int64_t> MulDiv(int64_t a, int64_t b, int64_t c, bool roundUp = false)
{
	if (a < 0 || b < 0 || c <= 0)
	{
		return std::nullopt;
	}
	const FWide product = Multiply(static_cast<uint64_t>(a), static_cast<uint64_t>(b));
	const uint64_t divisor = static_cast<uint64_t>(c);
	if (product.high >= divisor)
	{
		return std::nullopt; // the quotient needs more than 64 bits
	}
	uint64_t remainder = product.high;
	uint64_t quotient = 0;
	for (int bit = 63; bit >= 0; --bit) // long division; remainder stays below the divisor, itself below 2^63
	{
		remainder = (remainder << 1) | ((product.low >> bit) & 1u);
		quotient <<= 1;
		if (remainder >= divisor)
		{
			remainder -= divisor;
			quotient |= 1u;
		}
	}
	if (roundUp && remainder != 0)
	{
		++quotient;
	}
	if (quotient > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
	{
		return std::nullopt;
	}
	return static_cast<int64_t>(quotient);
}

constexpr int64_t kBasisPoints = 10000; // 100%
}
