#pragma once
#include "Platform/CoreTypes.h"
#include "Enums/Teams.h"

class FBattleController;

// Packs and unpacks the battle state for FBattleHistory and FBattleController::GetStateHash.
// Friend of the controller, units, status effects, team system, troupes and grid: it reads and writes their private
// state so the public classes need no extra setters.
//
// Record layout (all integers are LEB128 varints, signed ones zig-zag encoded; "ref" = pool blob index):
//   version(u8) turn(i) team(u8) requireWait(u8) nextId(v) tiles(ref) hasClient(u8) [client(ref)] unitCount(v)
//   per unit, troupes Player, Enemy, Neutral in their own order:
//     id(v) profile(ref) attributes(ref) weapons(ref) flags(u8: waited, hasPosition, onTile) [x(i) y(i)]
//     health(i) ap(i) move(i) equipped(i) statusCount(v) { slot<<1|builtin (v) type(u8) ticks(v) }
// The hash covers every byte except the refs themselves (and the client blob): for each ref it folds in the blob's
// own content hash, so it identifies the full battle state independently of any pool.
class FBattleStateCodec
{
public:
	using FInternFn = std::function<uint32(const std::vector<uint8>& blob, uint64 hash)>;
	using FLookupFn = std::function<const std::vector<uint8>*(uint32 index)>;

	// 2: each tile of the tile layer carries a flags byte (bit 0: blocks sight). Records live in memory only, so
	// only the current version is read.
	// 3: a unit's flags byte has bit 3, withdrawn (FBattleController::WithdrawUnit, DLL feature 14).
	static constexpr uint8 kFormatVersion = 3;

	// outBytes == nullptr: only the hash is computed (intern may be empty then).
	static uint64 Encode(const FBattleController& controller, const std::vector<uint8>* clientData,
	                     const FInternFn& intern, std::vector<uint8>* outBytes, int32* outTurn = nullptr,
	                     ETeams* outTeam = nullptr);

	// Every pool reference of a record, duplicates included (one per use). False on a malformed record.
	static bool CollectRefs(const std::vector<uint8>& bytes, std::vector<uint32>& refs);

	// Validates the record against the controller, then applies it. Nothing changes on failure.
	static bool Restore(FBattleController& controller, const std::vector<uint8>& bytes, const FLookupFn& lookup,
	                    std::vector<uint8>* outClientData);

	static uint64 HashBytes(const std::vector<uint8>& bytes);
};
