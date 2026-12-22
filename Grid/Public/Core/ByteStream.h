#pragma once
#include "Platform/GridTypes.h"
#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

// Little helpers for the binary save formats. Numbers are written as they sit in memory (little endian on every
// platform the game targets).
static_assert(std::endian::native == std::endian::little);

inline uint64 HashBytes(const uint8* bytes, size_t count) // FNV-1a
{
	uint64 hash = 14695981039346656037ull;
	for (size_t i = 0; i < count; ++i)
	{
		hash = (hash ^ bytes[i]) * 1099511628211ull;
	}
	return hash;
}

class FByteWriter
{
public:
	template <typename T>
	void Put(T value)
	{
		static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
		const size_t at = mBytes.size();
		mBytes.resize(at + sizeof(T));
		std::memcpy(mBytes.data() + at, &value, sizeof(T));
	}

	void PutCount(size_t count)
	{
		assert(count <= UINT32_MAX); // the format stores counts in 32 bits
		Put(static_cast<uint32>(count));
	}

	void PutString(const std::string& text)
	{
		PutCount(text.size());
		mBytes.insert(mBytes.end(), text.begin(), text.end());
	}

	// Magic, version, the payload and a checksum of all of it.
	std::vector<uint8> Seal(uint32 magic, uint16 version) const
	{
		FByteWriter sealed;
		sealed.Put(magic);
		sealed.Put(version);
		sealed.mBytes.insert(sealed.mBytes.end(), mBytes.begin(), mBytes.end());
		sealed.Put(HashBytes(sealed.mBytes.data(), sealed.mBytes.size()));
		return sealed.mBytes;
	}

private:
	std::vector<uint8> mBytes;
};

// Never reads past the end. After the first failure every read returns zero and Ok() is false.
class FByteReader
{
public:
	// Checks magic, version and checksum, then reads the payload.
	FByteReader(const std::vector<uint8>& bytes, uint32 magic, uint16 version) :
		mData(bytes.data()),
		mEnd(bytes.size())
	{
		constexpr size_t kTail = sizeof(uint64);
		if (bytes.size() < sizeof(magic) + sizeof(version) + kTail)
		{
			mOk = false;
			return;
		}
		uint64 stored = 0;
		std::memcpy(&stored, bytes.data() + bytes.size() - kTail, kTail);
		mEnd = bytes.size() - kTail;
		mOk = stored == HashBytes(bytes.data(), mEnd);
		const uint32 foundMagic = Get<uint32>();
		const uint16 foundVersion = Get<uint16>();
		mOk = mOk && foundMagic == magic && foundVersion == version;
	}

	bool Ok() const { return mOk; }
	size_t Remaining() const { return mOk ? mEnd - mAt : 0; }
	bool AtEnd() const { return mOk && mAt == mEnd; }
	void Fail() { mOk = false; }

	template <typename T>
	T Get()
	{
		static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>);
		T value{};
		if (!mOk || mEnd - mAt < sizeof(T))
		{
			mOk = false;
			return value;
		}
		std::memcpy(&value, mData + mAt, sizeof(T));
		mAt += sizeof(T);
		return value;
	}

	float Float() // finite only
	{
		const float value = Get<float>();
		if (!std::isfinite(value))
		{
			mOk = false;
			return 0.0f;
		}
		return value;
	}

	bool Bool()
	{
		const uint8 value = Get<uint8>();
		mOk = mOk && value <= 1;
		return value == 1;
	}

	// An enum whose values run from 0 to `last`.
	template <typename E>
	E Enum(E last)
	{
		const uint8 value = Get<uint8>();
		if (value > static_cast<uint8>(last))
		{
			mOk = false;
			return E{};
		}
		return static_cast<E>(value);
	}

	// A number of elements that each take at least `smallest` bytes, so a bad file cannot ask for huge memory.
	size_t Count(size_t smallest)
	{
		const size_t count = Get<uint32>();
		if (!mOk || count > (mEnd - mAt) / smallest)
		{
			mOk = false;
			return 0;
		}
		return count;
	}

	std::string String()
	{
		const size_t length = Count(1);
		if (!mOk)
		{
			return {};
		}
		std::string text(reinterpret_cast<const char*>(mData + mAt), length);
		mAt += length;
		return text;
	}

private:
	const uint8* mData = nullptr;
	size_t mAt = 0;
	size_t mEnd = 0;
	bool mOk = true;
};
