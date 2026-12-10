#pragma once
#include "Platform/CoreTypes.h"
#include "Enums/Teams.h"
#include <unordered_map>

class FBattleController;

// One saved battle state (see docs/features/12-battle-state-history.md).
struct BATTLEFIELD_API FBattleStateRecord
{
	uint64 hash = 0;              // identity of the battle state (equals FBattleController::GetStateHash() at capture)
	int32 turn = 0;               // copied from the record, for listing without decoding
	ETeams team = ETeams::Player; // team whose phase it was
	std::vector<uint8> bytes;     // packed dynamic state; refers to blobs in the owning history's pool
};

// Ordered list of compact battle states plus a de-duplicated pool of the data that rarely changes (unit profiles,
// attribute maps, weapon lists, tile layer, client blobs). Owns no battle: Capture reads a controller, Restore
// writes one. A record can only be restored through the history that captured it.
class BATTLEFIELD_API FBattleHistory
{
public:
	// 0 = unlimited. Over the cap the oldest record is dropped (indexes shift down by one).
	explicit FBattleHistory(int32 maxRecords = 0);

	// Packs the controller's current state. clientData is opaque, stored with the record and returned by Restore;
	// it is not part of the hash. Returns the new record index, -1 when the controller has no grid.
	int32 Capture(const FBattleController& controller, const std::vector<uint8>& clientData = {});

	// Puts the controller back in record `index`. The whole record is checked first: false (and nothing changed)
	// on a bad index, a grid size mismatch, a client status effect that cannot be rebuilt, or when called from
	// inside a controller callback or hook. outClientData receives the record's client blob (empty when none).
	bool Restore(FBattleController& controller, int32 index, std::vector<uint8>* outClientData = nullptr) const;

	// Restore + drop every record after `index`.
	bool RewindTo(FBattleController& controller, int32 index, std::vector<uint8>* outClientData = nullptr);

	// Keeps the first `count` records and releases pool blobs nobody uses any more.
	void Truncate(int32 count);
	void Clear();

	int32 GetCount() const;
	// Bad indexes return an empty record.
	const FBattleStateRecord& GetRecord(int32 index) const;
	// Last record with that hash, -1 if none.
	int32 FindByHash(uint64 hash) const;
	// Bytes used by records and pool (payload plus bookkeeping).
	size_t GetMemoryUsage() const;
	// Number of distinct blobs in the pool.
	int32 GetPoolBlobCount() const;

private:
	struct FBlob
	{
		std::vector<uint8> bytes;
		uint64 hash = 0;
		uint32 refs = 0;
	};

	uint32 Intern(const std::vector<uint8>& blob, uint64 hash);
	void ReleaseRecord(const FBattleStateRecord& record);
	const std::vector<uint8>* LookupBlob(uint32 index) const;

	int32 mMaxRecords = 0;
	std::vector<FBattleStateRecord> mRecords;
	std::vector<FBlob> mBlobs;
	std::vector<uint32> mFreeBlobs;
	std::unordered_multimap<uint64, uint32> mBlobIndex;
};
