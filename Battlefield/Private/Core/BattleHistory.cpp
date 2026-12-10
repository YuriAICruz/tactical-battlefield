#include "Core/BattleHistory.h"
#include "Core/BattleController.h"
#include "Core/BattleStateCodec.h"

FBattleHistory::FBattleHistory(int32 maxRecords) : mMaxRecords(std::max(maxRecords, 0))
{
}

int32 FBattleHistory::Capture(const FBattleController& controller, const std::vector<uint8>& clientData)
{
	if (!controller.GetGrid())
	{
		return -1;
	}

	FBattleStateRecord record;
	const FBattleStateCodec::FInternFn intern = [this](const std::vector<uint8>& blob, uint64 hash)
	{
		return Intern(blob, hash);
	};
	record.hash = FBattleStateCodec::Encode(controller, &clientData, intern, &record.bytes, &record.turn,
	                                        &record.team);
	record.bytes.shrink_to_fit();
	mRecords.push_back(std::move(record));

	if (mMaxRecords > 0 && static_cast<int32>(mRecords.size()) > mMaxRecords)
	{
		ReleaseRecord(mRecords.front());
		mRecords.erase(mRecords.begin());
	}
	return static_cast<int32>(mRecords.size()) - 1;
}

bool FBattleHistory::Restore(FBattleController& controller, int32 index, std::vector<uint8>* outClientData) const
{
	if (index < 0 || index >= GetCount())
	{
		return false;
	}

	const FBattleStateCodec::FLookupFn lookup = [this](uint32 blobIndex) { return LookupBlob(blobIndex); };
	return FBattleStateCodec::Restore(controller, mRecords[index].bytes, lookup, outClientData);
}

bool FBattleHistory::RewindTo(FBattleController& controller, int32 index, std::vector<uint8>* outClientData)
{
	if (!Restore(controller, index, outClientData))
	{
		return false;
	}
	Truncate(index + 1);
	return true;
}

void FBattleHistory::Truncate(int32 count)
{
	count = std::max(count, 0);
	while (static_cast<int32>(mRecords.size()) > count)
	{
		ReleaseRecord(mRecords.back());
		mRecords.pop_back();
	}
}

void FBattleHistory::Clear()
{
	mRecords.clear();
	mBlobs.clear();
	mFreeBlobs.clear();
	mBlobIndex.clear();
}

int32 FBattleHistory::GetCount() const
{
	return static_cast<int32>(mRecords.size());
}

const FBattleStateRecord& FBattleHistory::GetRecord(int32 index) const
{
	static const FBattleStateRecord kEmpty;
	if (index < 0 || index >= GetCount())
	{
		return kEmpty;
	}
	return mRecords[index];
}

int32 FBattleHistory::FindByHash(uint64 hash) const
{
	for (int32 i = GetCount() - 1; i >= 0; --i)
	{
		if (mRecords[i].hash == hash)
		{
			return i;
		}
	}
	return -1;
}

size_t FBattleHistory::GetMemoryUsage() const
{
	size_t total = sizeof(*this);
	for (const FBattleStateRecord& record : mRecords)
	{
		total += sizeof(record) + record.bytes.capacity();
	}
	for (const FBlob& blob : mBlobs)
	{
		total += sizeof(blob) + blob.bytes.capacity();
	}
	total += mFreeBlobs.capacity() * sizeof(uint32);
	total += mBlobIndex.size() * (sizeof(uint64) + sizeof(uint32) + 2 * sizeof(void*));
	return total;
}

int32 FBattleHistory::GetPoolBlobCount() const
{
	return static_cast<int32>(mBlobs.size() - mFreeBlobs.size());
}

uint32 FBattleHistory::Intern(const std::vector<uint8>& blob, uint64 hash)
{
	auto [first, last] = mBlobIndex.equal_range(hash);
	for (auto it = first; it != last; ++it)
	{
		FBlob& existing = mBlobs[it->second];
		if (existing.bytes == blob)
		{
			++existing.refs;
			return it->second;
		}
	}

	uint32 index;
	if (!mFreeBlobs.empty())
	{
		index = mFreeBlobs.back();
		mFreeBlobs.pop_back();
	}
	else
	{
		index = static_cast<uint32>(mBlobs.size());
		mBlobs.emplace_back();
	}
	FBlob& slot = mBlobs[index];
	slot.bytes = blob;
	slot.bytes.shrink_to_fit();
	slot.hash = hash;
	slot.refs = 1;
	mBlobIndex.emplace(hash, index);
	return index;
}

void FBattleHistory::ReleaseRecord(const FBattleStateRecord& record)
{
	std::vector<uint32> refs;
	FBattleStateCodec::CollectRefs(record.bytes, refs);
	for (uint32 index : refs)
	{
		if (index >= mBlobs.size() || mBlobs[index].refs == 0)
		{
			continue;
		}
		FBlob& blob = mBlobs[index];
		if (--blob.refs > 0)
		{
			continue;
		}

		auto [first, last] = mBlobIndex.equal_range(blob.hash);
		for (auto it = first; it != last; ++it)
		{
			if (it->second == index)
			{
				mBlobIndex.erase(it);
				break;
			}
		}
		blob.bytes.clear();
		blob.bytes.shrink_to_fit();
		mFreeBlobs.push_back(index);
	}
}

const std::vector<uint8>* FBattleHistory::LookupBlob(uint32 index) const
{
	if (index >= mBlobs.size() || mBlobs[index].refs == 0)
	{
		return nullptr;
	}
	return &mBlobs[index].bytes;
}
