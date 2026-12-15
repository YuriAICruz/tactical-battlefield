#include "Core/BattleStateCodec.h"
#include "Core/BattleController.h"
#include "Core/StatusEffects/StatusEffect.h"
#include "Platform/BattlefieldLog.h"
#include <array>
#include <set>
#include <typeinfo>
#include <unordered_map>

namespace
{
	constexpr ETeams kTroupeOrder[] = {ETeams::Player, ETeams::Enemy, ETeams::Neutral};

	constexpr uint8 kUnitWaited = 1 << 0;
	constexpr uint8 kUnitHasPosition = 1 << 1;
	constexpr uint8 kUnitOnTile = 1 << 2;
	constexpr uint8 kUnitWithdrawn = 1 << 3;

	bool IsBattleTeam(uint8 team)
	{
		return team == static_cast<uint8>(ETeams::Player) || team == static_cast<uint8>(ETeams::Enemy) ||
			team == static_cast<uint8>(ETeams::Neutral);
	}

	uint32 ZigZag(int32 value)
	{
		return (static_cast<uint32>(value) << 1) ^ static_cast<uint32>(value >> 31);
	}

	int32 UnZigZag(uint32 value)
	{
		return static_cast<int32>((value >> 1) ^ (~(value & 1) + 1));
	}

	// FNV-1a 64.
	struct FHasher
	{
		uint64 value = 14695981039346656037ull;

		void Byte(uint8 b)
		{
			value ^= b;
			value *= 1099511628211ull;
		}

		void U64(uint64 v)
		{
			for (int i = 0; i < 8; ++i)
			{
				Byte(static_cast<uint8>(v >> (i * 8)));
			}
		}
	};

	void PutVarint(std::vector<uint8>& out, uint64 value)
	{
		do
		{
			uint8 b = static_cast<uint8>(value & 0x7f);
			value >>= 7;
			if (value != 0)
			{
				b |= 0x80;
			}
			out.push_back(b);
		}
		while (value != 0);
	}

	void PutInt(std::vector<uint8>& out, int32 value)
	{
		PutVarint(out, ZigZag(value));
	}

	void PutString(std::vector<uint8>& out, const FName& text)
	{
		PutVarint(out, text.size());
		out.insert(out.end(), text.begin(), text.end());
	}

	void PutIntMap(std::vector<uint8>& out, const std::map<FName, int32>& values)
	{
		PutVarint(out, values.size());
		for (const auto& [key, value] : values) // std::map: already sorted by key (canonical)
		{
			PutString(out, key);
			PutInt(out, value);
		}
	}

	// Writes the record: every byte is hashed except refs, which fold in the blob's content hash instead.
	struct FWriter
	{
		std::vector<uint8>* out = nullptr;
		const FBattleStateCodec::FInternFn* intern = nullptr;
		FHasher hasher;
		std::vector<uint8> scratch;

		void Byte(uint8 b)
		{
			hasher.Byte(b);
			if (out)
			{
				out->push_back(b);
			}
		}

		void Var(uint64 value)
		{
			scratch.clear();
			PutVarint(scratch, value);
			for (uint8 b : scratch)
			{
				Byte(b);
			}
		}

		void Int(int32 value)
		{
			Var(ZigZag(value));
		}

		void Ref(const std::vector<uint8>& blob)
		{
			const uint64 blobHash = FBattleStateCodec::HashBytes(blob);
			hasher.U64(blobHash);
			if (out)
			{
				PutVarint(*out, (*intern)(blob, blobHash));
			}
		}

		// Not hashed (client data is not part of the battle state).
		void UnhashedByte(uint8 b)
		{
			if (out)
			{
				out->push_back(b);
			}
		}

		void UnhashedRef(const std::vector<uint8>& blob)
		{
			if (out)
			{
				PutVarint(*out, (*intern)(blob, FBattleStateCodec::HashBytes(blob)));
			}
		}
	};

	struct FReader
	{
		const uint8* data = nullptr;
		size_t size = 0;
		size_t pos = 0;
		bool ok = true;

		explicit FReader(const std::vector<uint8>& bytes) : data(bytes.data()), size(bytes.size())
		{
		}

		uint8 Byte()
		{
			if (!ok || pos >= size)
			{
				ok = false;
				return 0;
			}
			return data[pos++];
		}

		uint64 Var(uint64 max = UINT32_MAX)
		{
			uint64 value = 0;
			for (int shift = 0; shift < 64; shift += 7)
			{
				const uint8 b = Byte();
				if (!ok)
				{
					return 0;
				}
				value |= static_cast<uint64>(b & 0x7f) << shift;
				if ((b & 0x80) == 0)
				{
					if (value > max)
					{
						ok = false;
						return 0;
					}
					return value;
				}
			}
			ok = false;
			return 0;
		}

		int32 Int()
		{
			return UnZigZag(static_cast<uint32>(Var()));
		}

		FName String()
		{
			const uint64 length = Var();
			if (!ok || length > size - pos)
			{
				ok = false;
				return {};
			}
			FName text(reinterpret_cast<const char*>(data + pos), static_cast<size_t>(length));
			pos += static_cast<size_t>(length);
			return text;
		}

		std::map<FName, int32> IntMap()
		{
			std::map<FName, int32> values;
			const uint64 count = Var();
			for (uint64 i = 0; ok && i < count; ++i)
			{
				FName key = String();
				const int32 value = Int();
				if (ok && !values.emplace(std::move(key), value).second)
				{
					ok = false; // duplicate key: not a canonical blob
				}
			}
			return values;
		}

		bool AtEnd() const
		{
			return ok && pos == size;
		}
	};

	struct FDecodedStatus
	{
		uint8 slot = 0;
		bool builtin = true;
		uint8 type = 0;
		uint32 ticks = 0;
	};

	struct FDecodedUnit
	{
		uint32 id = 0;
		ETeams team = ETeams::Player;
		FName name;
		FName tag;
		FBaseUnit::FCombatStats stats;
		FBaseUnit::FTurnResources baseResources;
		FBaseUnit::FTurnResources currentResources;
		std::map<FName, int32> attributes;
		std::vector<FWeaponDef> weapons;
		int32 equipped = 0;
		bool waited = false;
		bool hasPosition = false;
		bool onTile = false;
		bool withdrawn = false;
		FGrid::FGridCoordinate position;
		std::vector<FDecodedStatus> statuses;
	};

	struct FDecodedState
	{
		int32 turn = 0;
		ETeams team = ETeams::Player;
		bool requireWait = false;
		uint32 nextId = 0;
		uint32 width = 0;
		uint32 height = 0;
		std::vector<std::pair<int8, int32>> tiles;
		std::vector<uint8> tileFlags; // one per tile
		bool hasClient = false;
		uint32 clientRef = 0;
		std::vector<FDecodedUnit> units;
	};

	constexpr uint8 kTileBlocksSight = 1 << 0;

	bool ParseTiles(const std::vector<uint8>& blob, FDecodedState& state)
	{
		FReader reader(blob);
		state.width = static_cast<uint32>(reader.Var(UINT16_MAX));
		state.height = static_cast<uint32>(reader.Var(UINT16_MAX));
		const size_t count = static_cast<size_t>(state.width) * state.height;
		if (!reader.ok || count > blob.size())
		{
			return false;
		}
		state.tiles.resize(count);
		state.tileFlags.assign(count, 0);
		for (size_t i = 0; i < count; ++i)
		{
			state.tiles[i].first = static_cast<int8>(reader.Byte());
			state.tiles[i].second = reader.Int();
			state.tileFlags[i] = reader.Byte();
			if (state.tileFlags[i] & ~kTileBlocksSight)
			{
				return false;
			}
		}
		return reader.AtEnd();
	}

	bool ParseProfile(const std::vector<uint8>& blob, FDecodedUnit& unit)
	{
		FReader reader(blob);
		const uint8 team = reader.Byte();
		unit.team = static_cast<ETeams>(team);
		unit.name = reader.String();
		unit.tag = reader.String();
		unit.stats.maxHealth = reader.Int();
		unit.stats.armor = reader.Int();
		unit.stats.aim = reader.Int();
		unit.stats.dodge = reader.Int();
		unit.baseResources.ap = reader.Int();
		unit.baseResources.move = reader.Int();
		return reader.AtEnd() && IsBattleTeam(team);
	}

	bool ParseAttributes(const std::vector<uint8>& blob, FDecodedUnit& unit)
	{
		FReader reader(blob);
		unit.attributes = reader.IntMap();
		return reader.AtEnd();
	}

	bool ParseWeapons(const std::vector<uint8>& blob, FDecodedUnit& unit)
	{
		FReader reader(blob);
		const uint64 count = reader.Var();
		if (!reader.ok || count > blob.size())
		{
			return false;
		}
		unit.weapons.resize(static_cast<size_t>(count));
		for (FWeaponDef& weapon : unit.weapons)
		{
			weapon.id = reader.String();
			weapon.name = reader.String();
			weapon.minRange = reader.Int();
			weapon.maxRange = reader.Int();
			weapon.baseDamage = reader.Int();
			weapon.apCost = reader.Int();
			weapon.typeTag = reader.Int();
			weapon.properties = reader.IntMap();
		}
		return reader.AtEnd();
	}

	// Parses a record. With a lookup the blobs are parsed into `state`; without one only the refs are collected.
	bool ParseRecord(const std::vector<uint8>& bytes, const FBattleStateCodec::FLookupFn* lookup,
	                 FDecodedState* state, std::vector<uint32>* refs)
	{
		FDecodedState scratch;
		FDecodedState& out = state ? *state : scratch;
		FReader reader(bytes);

		auto readRef = [&](auto&& parse) -> bool
		{
			const uint32 index = static_cast<uint32>(reader.Var());
			if (!reader.ok)
			{
				return false;
			}
			if (refs)
			{
				refs->push_back(index);
			}
			if (!lookup)
			{
				return true;
			}
			const std::vector<uint8>* blob = (*lookup)(index);
			return blob && parse(*blob);
		};

		if (reader.Byte() != FBattleStateCodec::kFormatVersion)
		{
			return false;
		}
		out.turn = reader.Int();
		const uint8 team = reader.Byte();
		out.team = static_cast<ETeams>(team);
		const uint8 requireWait = reader.Byte();
		out.requireWait = requireWait != 0;
		out.nextId = static_cast<uint32>(reader.Var());
		if (!reader.ok || !IsBattleTeam(team) || requireWait > 1)
		{
			return false;
		}
		if (!readRef([&](const std::vector<uint8>& blob) { return ParseTiles(blob, out); }))
		{
			return false;
		}
		const uint8 hasClient = reader.Byte();
		out.hasClient = hasClient == 1;
		if (!reader.ok || hasClient > 1)
		{
			return false;
		}
		if (out.hasClient)
		{
			out.clientRef = static_cast<uint32>(reader.Var());
			if (!reader.ok)
			{
				return false;
			}
			if (refs)
			{
				refs->push_back(out.clientRef);
			}
			if (lookup && !(*lookup)(out.clientRef))
			{
				return false;
			}
		}

		const uint64 unitCount = reader.Var();
		if (!reader.ok || unitCount > bytes.size())
		{
			return false;
		}
		out.units.resize(static_cast<size_t>(unitCount));
		for (FDecodedUnit& unit : out.units)
		{
			unit.id = static_cast<uint32>(reader.Var());
			if (!readRef([&](const std::vector<uint8>& blob) { return ParseProfile(blob, unit); }) ||
				!readRef([&](const std::vector<uint8>& blob) { return ParseAttributes(blob, unit); }) ||
				!readRef([&](const std::vector<uint8>& blob) { return ParseWeapons(blob, unit); }))
			{
				return false;
			}
			const uint8 flags = reader.Byte();
			if (flags & ~(kUnitWaited | kUnitHasPosition | kUnitOnTile | kUnitWithdrawn))
			{
				return false;
			}
			unit.waited = (flags & kUnitWaited) != 0;
			unit.hasPosition = (flags & kUnitHasPosition) != 0;
			unit.onTile = (flags & kUnitOnTile) != 0;
			unit.withdrawn = (flags & kUnitWithdrawn) != 0;
			if (unit.hasPosition)
			{
				unit.position.x = reader.Int();
				unit.position.y = reader.Int();
			}
			unit.stats.health = reader.Int();
			unit.currentResources.ap = reader.Int();
			unit.currentResources.move = reader.Int();
			unit.equipped = reader.Int();
			const uint64 statusCount = reader.Var(MAX_EFFECTS_PER_UNIT);
			if (!reader.ok)
			{
				return false;
			}
			unit.statuses.resize(static_cast<size_t>(statusCount));
			for (FDecodedStatus& status : unit.statuses)
			{
				const uint64 slotAndKind = reader.Var();
				status.slot = static_cast<uint8>(slotAndKind >> 1);
				status.builtin = (slotAndKind & 1) != 0;
				status.type = reader.Byte();
				status.ticks = static_cast<uint32>(reader.Var());
				if ((slotAndKind >> 1) >= MAX_EFFECTS_PER_UNIT)
				{
					return false;
				}
			}
		}
		return reader.AtEnd();
	}

	// Consistency checks that need no controller.
	bool ValidateState(const FDecodedState& state)
	{
		std::set<uint32> ids;
		std::set<std::pair<int32, int32>> occupied;
		for (const FDecodedUnit& unit : state.units)
		{
			if (unit.id >= state.nextId || !ids.insert(unit.id).second)
			{
				return false;
			}
			if ((unit.onTile && !unit.hasPosition) || (unit.onTile && unit.withdrawn))
			{
				return false;
			}
			if (unit.hasPosition)
			{
				const FGrid::FGridCoordinate& p = unit.position;
				if (p.x < 0 || p.y < 0 || static_cast<uint32>(p.x) >= state.width ||
					static_cast<uint32>(p.y) >= state.height)
				{
					return false;
				}
				if (unit.onTile && !occupied.insert({p.x, p.y}).second)
				{
					return false;
				}
			}
			std::set<uint8> slots;
			std::set<uint8> types;
			for (const FDecodedStatus& status : unit.statuses)
			{
				if (!slots.insert(status.slot).second || !types.insert(status.type).second)
				{
					return false;
				}
			}
		}
		// Troupe order: Player units first, then Enemy, then Neutral.
		int lastGroup = 0;
		for (const FDecodedUnit& unit : state.units)
		{
			const int group = unit.team == ETeams::Player ? 0 : unit.team == ETeams::Enemy ? 1 : 2;
			if (group < lastGroup)
			{
				return false;
			}
			lastGroup = group;
		}
		return true;
	}
}

uint64 FBattleStateCodec::HashBytes(const std::vector<uint8>& bytes)
{
	FHasher hasher;
	for (uint8 b : bytes)
	{
		hasher.Byte(b);
	}
	return hasher.value;
}

uint64 FBattleStateCodec::Encode(const FBattleController& controller, const std::vector<uint8>* clientData,
                                 const FInternFn& intern, std::vector<uint8>* outBytes, int32* outTurn,
                                 ETeams* outTeam)
{
	const FGrid* grid = controller.mpGrid;
	const FTeamSystem& teams = controller.mTeamSystem;

	FWriter writer;
	writer.out = outBytes;
	writer.intern = &intern;
	if (outBytes)
	{
		outBytes->clear();
	}

	writer.Byte(kFormatVersion);
	writer.Int(controller.mTurnCount);
	writer.Byte(static_cast<uint8>(teams.mCurrentTeam));
	writer.Byte(teams.mRequireWait ? 1 : 0);
	writer.Var(teams.mCurrentTeamsUnitsCount);

	std::vector<uint8> blob;
	// Grid calls cross into Grid.dll: read the size once, not per tile.
	const int32 gridWidth = grid->GetWidth();
	const int32 gridHeight = grid->GetHeight();
	PutVarint(blob, gridWidth);
	PutVarint(blob, gridHeight);
	for (int32 y = 0; y < gridHeight; ++y)
	{
		for (int32 x = 0; x < gridWidth; ++x)
		{
			const FGrid::FTileData& tile = *grid->TryGetTile(x, y);
			blob.push_back(static_cast<uint8>(tile.weight));
			PutInt(blob, tile.tag);
			blob.push_back(tile.blocksSight ? kTileBlocksSight : 0);
		}
	}
	writer.Ref(blob);

	const bool hasClient = clientData && !clientData->empty();
	writer.UnhashedByte(hasClient ? 1 : 0);
	if (hasClient)
	{
		writer.UnhashedRef(*clientData);
	}

	std::vector<const FBaseUnit*> units;
	for (ETeams team : kTroupeOrder)
	{
		controller.mBattlefield.GetTroupe(team)->GetUnits(units, false);
	}
	writer.Var(units.size());

	for (const FBaseUnit* unit : units)
	{
		writer.Var(unit->GetUnitId());

		blob.clear();
		blob.push_back(static_cast<uint8>(unit->GetTeam()));
		PutString(blob, unit->mName);
		PutString(blob, unit->mTag);
		PutInt(blob, unit->mBaseCombatStats.maxHealth);
		PutInt(blob, unit->mBaseCombatStats.armor);
		PutInt(blob, unit->mBaseCombatStats.aim);
		PutInt(blob, unit->mBaseCombatStats.dodge);
		PutInt(blob, unit->mBaseTurnResources.ap);
		PutInt(blob, unit->mBaseTurnResources.move);
		writer.Ref(blob);

		blob.clear();
		PutIntMap(blob, unit->mAttributes);
		writer.Ref(blob);

		blob.clear();
		PutVarint(blob, unit->mWeapons.size());
		for (const FWeaponDef& weapon : unit->mWeapons)
		{
			PutString(blob, weapon.id);
			PutString(blob, weapon.name);
			PutInt(blob, weapon.minRange);
			PutInt(blob, weapon.maxRange);
			PutInt(blob, weapon.baseDamage);
			PutInt(blob, weapon.apCost);
			PutInt(blob, weapon.typeTag);
			PutIntMap(blob, weapon.properties);
		}
		writer.Ref(blob);

		uint8 flags = unit->mHasWaited ? kUnitWaited : 0;
		if (unit->mWithdrawn)
		{
			flags |= kUnitWithdrawn;
		}
		FGrid::FGridCoordinate position;
		if (grid->TryGetRecordedPosition(unit, position))
		{
			flags |= kUnitHasPosition;
			const FGrid::FTileData* tile = grid->TryGetTile(position);
			if (tile && tile->unit == unit)
			{
				flags |= kUnitOnTile;
			}
		}
		writer.Byte(flags);
		if (flags & kUnitHasPosition)
		{
			writer.Int(position.x);
			writer.Int(position.y);
		}
		writer.Int(unit->mBaseCombatStats.health);
		writer.Int(unit->mCurrentTurnResources.ap);
		writer.Int(unit->mCurrentTurnResources.move);
		writer.Int(unit->mEquippedWeapon);

		uint32 statusCount = 0;
		for (const auto& effect : unit->mStatusEffectsBuffer)
		{
			statusCount += effect ? 1u : 0u;
		}
		writer.Var(statusCount);
		for (uint8 slot = 0; slot < MAX_EFFECTS_PER_UNIT; ++slot)
		{
			const FBaseStatusEffect* effect = unit->mStatusEffectsBuffer[slot].get();
			if (!effect)
			{
				continue;
			}
			const bool builtin = typeid(*effect) == typeid(FStatusEffect);
			writer.Var((static_cast<uint32>(slot) << 1) | (builtin ? 1u : 0u));
			writer.Byte(effect->GetType());
			writer.Var(effect->mTicks);
		}
	}

	if (outTurn)
	{
		*outTurn = controller.mTurnCount;
	}
	if (outTeam)
	{
		*outTeam = teams.mCurrentTeam;
	}
	return writer.hasher.value;
}

bool FBattleStateCodec::CollectRefs(const std::vector<uint8>& bytes, std::vector<uint32>& refs)
{
	return ParseRecord(bytes, nullptr, nullptr, &refs);
}

bool FBattleStateCodec::Restore(FBattleController& controller, const std::vector<uint8>& bytes,
                                const FLookupFn& lookup, std::vector<uint8>* outClientData)
{
	if (!controller.mpGrid || controller.mRestoring || controller.mResolvingAttack ||
		controller.mCallbackDepth > 0)
	{
		return false;
	}

	// ---- Phase 1: decode and validate. Nothing in the battle changes here. ----
	FDecodedState state;
	if (!ParseRecord(bytes, &lookup, &state, nullptr) || !ValidateState(state))
	{
		BF_LOG(Error, "FBattleHistory/Restore: malformed record");
		return false;
	}

	FGrid& grid = *controller.mpGrid;
	if (state.width != grid.GetWidth() || state.height != grid.GetHeight())
	{
		BF_LOG(Error, "FBattleHistory/Restore: grid size mismatch");
		return false;
	}

	std::unordered_map<uint32, FBaseUnit*> existing;
	{
		std::vector<const FBaseUnit*> units;
		for (ETeams team : kTroupeOrder)
		{
			controller.mBattlefield.GetTroupe(team)->GetUnits(units, false);
		}
		for (const FBaseUnit* unit : units)
		{
			existing[unit->GetUnitId()] = const_cast<FBaseUnit*>(unit);
		}
	}

	struct FPrepared
	{
		FBaseUnit* unit = nullptr;               // the unit the record entry ends up in
		std::unique_ptr<FBaseUnit> created;      // set when the unit is recreated
		std::array<std::unique_ptr<FBaseStatusEffect>, MAX_EFFECTS_PER_UNIT> effects;
		std::array<int, MAX_EFFECTS_PER_UNIT> reuseSlot; // old slot whose effect object is kept, -1 = none
	};
	std::vector<FPrepared> prepared(state.units.size());

	struct FRestoreGuard
	{
		bool& flag;
		explicit FRestoreGuard(bool& f) : flag(f) { flag = true; }
		~FRestoreGuard() { flag = false; }
	} guard(controller.mRestoring);

	for (size_t i = 0; i < state.units.size(); ++i)
	{
		const FDecodedUnit& decoded = state.units[i];
		FPrepared& entry = prepared[i];
		entry.reuseSlot.fill(-1);

		auto it = existing.find(decoded.id);
		if (it != existing.end() && it->second->GetTeam() == decoded.team)
		{
			entry.unit = it->second;
		}
		else
		{
			entry.created = std::make_unique<FUnit>(decoded.id, decoded.stats, decoded.baseResources,
			                                         FBaseUnit::FCombatWeapon{}, decoded.team);
			entry.unit = entry.created.get();
		}

		for (const FDecodedStatus& status : decoded.statuses)
		{
			if (status.builtin)
			{
				entry.effects[status.slot] = std::make_unique<FStatusEffect>(entry.unit, status.type);
				continue;
			}

			// Client effect: keep the unit's own object of that type when it has one, else ask the client.
			if (!entry.created)
			{
				for (int slot = 0; slot < MAX_EFFECTS_PER_UNIT; ++slot)
				{
					const FBaseStatusEffect* current = entry.unit->mStatusEffectsBuffer[slot].get();
					if (current && current->GetType() == status.type && typeid(*current) != typeid(FStatusEffect))
					{
						entry.reuseSlot[status.slot] = slot;
						break;
					}
				}
			}
			if (entry.reuseSlot[status.slot] >= 0)
			{
				continue;
			}

			std::unique_ptr<FBaseStatusEffect> effect;
			if (controller.OnRestoreStatusEffect)
			{
				effect = controller.OnRestoreStatusEffect(*entry.unit, status.type, status.ticks);
			}
			if (!effect || effect->GetUnit() != entry.unit || effect->GetType() != status.type)
			{
				BF_LOG(Error, "FBattleHistory/Restore: cannot rebuild client status %d of unit %u",
				       static_cast<int>(status.type), decoded.id);
				return false;
			}
			entry.effects[status.slot] = std::move(effect);
		}
	}

	if (outClientData)
	{
		outClientData->clear();
		if (state.hasClient)
		{
			*outClientData = *lookup(state.clientRef);
		}
	}

	// ---- Phase 2: apply. Nothing below can fail. ----
	grid.ClearUnits();
	const size_t gridWidth = grid.GetWidth();
	for (size_t i = 0; i < state.tiles.size(); ++i)
	{
		const int32 x = static_cast<int32>(i % gridWidth);
		const int32 y = static_cast<int32>(i / gridWidth);
		grid.SetTile(x, y, state.tiles[i].first, state.tiles[i].second);
		grid.SetTileBlocksSight(x, y, (state.tileFlags[i] & kTileBlocksSight) != 0);
	}

	// Take every unit out of its troupe; the ones the record does not keep die with `graveyard`.
	std::unordered_map<FBaseUnit*, std::unique_ptr<FBaseUnit>> graveyard;
	for (ETeams team : kTroupeOrder)
	{
		FTroupe* troupe = controller.mBattlefield.GetTroupe(team);
		for (std::unique_ptr<FBaseUnit>& unit : troupe->mUnits)
		{
			FBaseUnit* raw = unit.get();
			graveyard.emplace(raw, std::move(unit));
		}
		troupe->mUnits.clear();
	}

	std::vector<FBaseUnit*> byId;
	for (size_t i = 0; i < state.units.size(); ++i)
	{
		const FDecodedUnit& decoded = state.units[i];
		FPrepared& entry = prepared[i];
		FBaseUnit* unit = entry.unit;

		std::unique_ptr<FBaseUnit> owned;
		if (entry.created)
		{
			owned = std::move(entry.created);
		}
		else
		{
			auto it = graveyard.find(unit);
			owned = std::move(it->second);
			graveyard.erase(it);
		}
		controller.mBattlefield.GetTroupe(decoded.team)->mUnits.push_back(std::move(owned));
		byId.push_back(unit);

		unit->SetTeam(decoded.team);
		unit->mName = decoded.name;
		unit->mTag = decoded.tag;
		unit->mBaseCombatStats = decoded.stats;
		unit->mBaseTurnResources = decoded.baseResources;
		unit->mCurrentTurnResources = decoded.currentResources;
		unit->mAttributes = decoded.attributes;
		unit->mWeapons = decoded.weapons;
		unit->mEquippedWeapon = decoded.equipped;
		unit->mHasWaited = decoded.waited;
		unit->mWithdrawn = decoded.withdrawn;

		std::array<std::unique_ptr<FBaseStatusEffect>, MAX_EFFECTS_PER_UNIT> effects;
		for (int slot = 0; slot < MAX_EFFECTS_PER_UNIT; ++slot)
		{
			if (entry.reuseSlot[slot] >= 0)
			{
				effects[slot] = std::move(unit->mStatusEffectsBuffer[entry.reuseSlot[slot]]);
			}
			else
			{
				effects[slot] = std::move(entry.effects[slot]);
			}
		}
		for (const FDecodedStatus& status : decoded.statuses)
		{
			effects[status.slot]->mTicks = status.ticks;
		}
		for (int slot = 0; slot < MAX_EFFECTS_PER_UNIT; ++slot)
		{
			unit->mStatusEffectsBuffer[slot] = std::move(effects[slot]);
		}

		if (decoded.hasPosition)
		{
			grid.RestoreUnitPosition(unit, decoded.position, decoded.onTile);
		}
	}

	FTeamSystem& teams = controller.mTeamSystem;
	std::sort(byId.begin(), byId.end(),
	          [](const FBaseUnit* a, const FBaseUnit* b) { return a->GetUnitId() < b->GetUnitId(); });
	teams.mActors.assign(byId.begin(), byId.end());
	teams.mCurrentTeamsUnitsCount = state.nextId;
	teams.mCurrentTeam = state.team;
	teams.mRequireWait = state.requireWait;
	controller.mTurnCount = state.turn;

	for (FBaseUnit* unit : byId)
	{
		controller.InstallUnitHooks(unit);
	}
	graveyard.clear();

	controller.mRestoring = false;
	controller.Notify(controller.OnStateRestored, state.turn, state.team);
	return true;
}
