// Edge walls and cover of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>

namespace
{
	FSpot Beside(const FSpot& spot, EDirection side)
	{
		constexpr int32 kX[] = {1, 0, -1, 0};
		constexpr int32 kY[] = {0, 1, 0, -1};
		const int32 i = static_cast<int32>(side) & 3;
		return {spot.layer, spot.x + kX[i], spot.y + kY[i]};
	}

	ECover Lower(ECover level)
	{
		return level == ECover::Full ? ECover::Half : ECover::None;
	}
}

uint64 FBattlefield::EdgeKey(const FSpot& spot, EDirection side)
{
	// The West and North sides belong to the neighbour as its East and South, so an edge has one key.
	const FSpot owner = side == EDirection::West || side == EDirection::North ? Beside(spot, side) : spot;
	const uint64 south = side == EDirection::South || side == EDirection::North ? 1u : 0u;
	// +1 keeps the border cells at x or y = -1 positive; a side is at most 65535.
	return (static_cast<uint64>(owner.layer) << 40) | (static_cast<uint64>(owner.y + 1) << 20) |
		(static_cast<uint64>(owner.x + 1) << 1) | south;
}

bool FBattlefield::SetEdge(const FSpot& spot, EDirection side, EEdgeKind kind)
{
	if (!IsValid(spot))
	{
		return false;
	}
	if (kind == EEdgeKind::Open)
	{
		// A side that belongs to a wall stays closed until the wall is removed.
		if (mState->wallSides.contains(EdgeKey(spot, side)))
		{
			return false;
		}
		mState->edges.erase(EdgeKey(spot, side));
	}
	else
	{
		mState->edges[EdgeKey(spot, side)] = kind;
	}
	Publish(EBattlefieldChange::Edge, 0, spot);
	return true;
}

EEdgeKind FBattlefield::GetEdge(const FSpot& spot, EDirection side) const
{
	if (!IsValid(spot))
	{
		return EEdgeKind::Open;
	}
	const auto found = mState->edges.find(EdgeKey(spot, side));
	return found == mState->edges.end() ? EEdgeKind::Open : found->second;
}

bool FBattlefield::SetDoorOpen(const FSpot& spot, EDirection side, bool open)
{
	const EEdgeKind kind = GetEdge(spot, side);
	if (kind != EEdgeKind::DoorClosed && kind != EEdgeKind::DoorOpen)
	{
		return false;
	}
	return SetEdge(spot, side, open ? EEdgeKind::DoorOpen : EEdgeKind::DoorClosed);
}

bool FBattlefield::EdgesBlock(const FSpot& a, const FSpot& b, bool forSight) const
{
	const auto crosses = [&](const FSpot& from, const FSpot& to)
	{
		const EDirection side = to.x > from.x ? EDirection::East
			                        : to.x < from.x ? EDirection::West
			                        : to.y > from.y ? EDirection::South : EDirection::North;
		const EEdgeKind kind = GetEdge(from, side);
		if (forSight)
		{
			return kind == EEdgeKind::Wall || kind == EEdgeKind::DoorClosed;
		}
		return kind != EEdgeKind::Open && kind != EEdgeKind::DoorOpen;
	};
	if (mState->edges.empty() || (a.x == b.x && a.y == b.y))
	{
		return false;
	}
	if (a.x == b.x || a.y == b.y)
	{
		return crosses(a, b);
	}
	// Through a corner there are two ways round. Movement needs both open (no corner cutting); sight needs one.
	const FSpot first{a.layer, b.x, a.y};
	const FSpot second{a.layer, a.x, b.y};
	const bool viaFirst = crosses(a, first) || crosses(first, b);
	const bool viaSecond = crosses(a, second) || crosses(second, b);
	return forSight ? viaFirst && viaSecond : viaFirst || viaSecond;
}

ECover FBattlefield::GetCellCover(const FSpot& spot) const
{
	if (!IsValid(spot))
	{
		return ECover::None;
	}
	const FTerrainType* type = FindTerrain(GetTerrain(spot));
	ECover best = type ? type->cover : ECover::None;
	for (const int32 id : GetObjectsAt(spot))
	{
		best = std::max(best, GetObject(id)->cover);
	}
	return best;
}

ECover FBattlefield::SideCover(const FSpot& spot, EDirection side, float attackerGround, const FSpot* attacker) const
{
	const float ground = GetElevation(spot);
	// A source counts one level less for an attacker at least one unit above its top.
	const auto seen = [attackerGround](ECover level, float top)
	{
		return attackerGround >= top + 1.0f ? Lower(level) : level;
	};

	ECover best = ECover::None;
	switch (GetEdge(spot, side))
	{
	case EEdgeKind::Wall:
	case EEdgeKind::DoorClosed:
		best = seen(ECover::Full, ground + 2.0f);
		break;
	case EEdgeKind::Window:
	case EEdgeKind::Low:
		best = seen(ECover::Half, ground + 1.0f);
		break;
	default:
		break;
	}

	const FSpot next = Beside(spot, side);
	// What an adjacent attacker stands on or in does not shield the target from them; only the edge does.
	if (!HasSurface(next) || (attacker && next == *attacker))
	{
		return best;
	}
	const float nextGround = GetElevation(next);
	if (nextGround >= ground + 2.0f)
	{
		best = std::max(best, seen(ECover::Full, nextGround));
	}
	else if (nextGround >= ground + 1.0f)
	{
		best = std::max(best, seen(ECover::Half, nextGround));
	}
	const FTerrainType* type = FindTerrain(GetTerrain(next));
	if (type)
	{
		const float height = type->sightHeight > 0.0f ? type->sightHeight : 2.0f;
		if (type->blocksSight)
		{
			best = std::max(best, seen(ECover::Full, nextGround + height));
		}
		if (type->cover != ECover::None)
		{
			best = std::max(best, seen(type->cover, nextGround + 1.0f));
		}
	}
	for (const int32 id : GetObjectsAt(next))
	{
		const FEnvironmentObject& object = *GetObject(id);
		// Something hanging above head height covers nobody.
		if (object.zOffset < 1.0f)
		{
			const ECover level = object.blocksSight ? ECover::Full : object.cover;
			best = std::max(best, seen(level, nextGround + object.zOffset + object.height));
		}
	}
	return best;
}

ECover FBattlefield::GetSideCover(const FSpot& spot, EDirection side) const
{
	return IsValid(spot) ? SideCover(spot, side, GetElevation(spot), nullptr) : ECover::None;
}

ECover FBattlefield::GetCover(const FSpot& target, const FSpot& attacker) const
{
	if (!IsValid(target) || !IsValid(attacker) || target.layer != attacker.layer ||
		(target.x == attacker.x && target.y == attacker.y))
	{
		return ECover::None;
	}
	const float from = GetElevation(attacker);
	ECover level = ECover::Full;
	// The side the attacker is mostly on; both on an exact diagonal.
	const int32 dx = std::abs(attacker.x - target.x);
	const int32 dy = std::abs(attacker.y - target.y);
	if (dx >= dy)
	{
		const EDirection side = attacker.x > target.x ? EDirection::East : EDirection::West;
		level = std::min(level, SideCover(target, side, from, &attacker));
	}
	if (dy >= dx)
	{
		const EDirection side = attacker.y > target.y ? EDirection::South : EDirection::North;
		level = std::min(level, SideCover(target, side, from, &attacker));
	}
	// Standing in cover (a bush, a trench) counts from every side.
	return std::max(level, GetCellCover(target));
}

ECover FBattlefield::GetUnitCover(uint32 unitId, const FSpot& attacker) const
{
	const std::vector<FSpot> cells = GetUnitCells(unitId);
	if (cells.empty())
	{
		return ECover::None;
	}
	ECover level = ECover::Full;
	for (const FSpot& cell : cells)
	{
		level = std::min(level, GetCover(cell, attacker));
	}
	return level;
}

bool FBattlefield::GetUnitFacingCover(uint32 unitId, ECover (&out)[4]) const
{
	const FUnitRecord* unit = GetUnit(unitId);
	if (unit == nullptr)
	{
		return false;
	}
	const std::vector<FSpot> cells = CellsOf(*unit);
	for (int32 i = 0; i < 4; ++i)
	{
		const EDirection side = static_cast<EDirection>((unit->rotation + i) & 3);
		// The best cover along that flank of the body.
		ECover best = ECover::None;
		for (const FSpot& cell : cells)
		{
			if (std::ranges::find(cells, Beside(cell, side)) == cells.end())
			{
				best = std::max(best, GetSideCover(cell, side));
			}
		}
		out[i] = best;
	}
	return true;
}
