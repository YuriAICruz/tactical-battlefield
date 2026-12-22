#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>

namespace
{
	bool Holds(const std::vector<FGrid::FGridCoordinate>& cells, const FGrid::FGridCoordinate& coord)
	{
		return std::ranges::find(cells, coord) != cells.end();
	}
}

void FBattlefield::SetZoneOverlapRule(EZoneOverlap rule)
{
	mState->zoneOverlap = rule;
}

bool FBattlefield::AddZone(const FDeploymentZone& zone)
{
	if (zone.id <= 0 || zone.teams == ETeams::Null || zone.cells.empty() || mState->zones.contains(zone.id))
	{
		return false;
	}
	for (const FCoord& coord : zone.cells)
	{
		if (!IsValid({zone.layer, coord.x, coord.y}) || std::ranges::count(zone.cells, coord) != 1)
		{
			return false;
		}
		if (mState->zoneOverlap == EZoneOverlap::Allow)
		{
			continue;
		}
		for (const auto& [id, other] : mState->zones)
		{
			const bool forbidden = mState->zoneOverlap == EZoneOverlap::Reject || other.teams != zone.teams;
			if (forbidden && other.layer == zone.layer && Holds(other.cells, coord))
			{
				return false;
			}
		}
	}
	mState->zones.emplace(zone.id, zone);
	Publish(EBattlefieldChange::Zone, static_cast<uint32>(zone.id), {zone.layer, zone.cells[0].x, zone.cells[0].y});
	return true;
}

bool FBattlefield::RemoveZone(int32 id)
{
	if (mState->zones.erase(id) == 0)
	{
		return false;
	}
	Publish(EBattlefieldChange::Zone, static_cast<uint32>(id), {});
	return true;
}

const FDeploymentZone* FBattlefield::GetZone(int32 id) const
{
	const auto found = mState->zones.find(id);
	return found == mState->zones.end() ? nullptr : &found->second;
}

std::vector<int32> FBattlefield::GetZonesAt(const FSpot& spot) const
{
	std::vector<int32> ids;
	for (const auto& [id, zone] : mState->zones)
	{
		if (zone.layer == spot.layer && Holds(zone.cells, spot.Coord()))
		{
			ids.push_back(id);
		}
	}
	return ids;
}

std::vector<int32> FBattlefield::GetZonesOfTeam(ETeams team) const
{
	std::vector<int32> ids;
	for (const auto& [id, zone] : mState->zones)
	{
		if (HasFlag(zone.teams, team))
		{
			ids.push_back(id);
		}
	}
	return ids;
}

std::vector<FSpot> FBattlefield::GetZoneOverlap(int32 a, int32 b) const
{
	std::vector<FSpot> shared;
	const FDeploymentZone* first = GetZone(a);
	const FDeploymentZone* second = GetZone(b);
	if (first == nullptr || second == nullptr || first->layer != second->layer)
	{
		return shared;
	}
	for (const FCoord& coord : first->cells)
	{
		const FSpot spot{first->layer, coord.x, coord.y};
		if (Holds(second->cells, coord) && std::ranges::find(shared, spot) == shared.end())
		{
			shared.push_back(spot);
		}
	}
	return shared;
}

bool FBattlefield::GetZoneOccupancy(int32 id, std::vector<FSpot>& freeCells, std::vector<FSpot>& occupied) const
{
	freeCells.clear();
	occupied.clear();
	const FDeploymentZone* zone = GetZone(id);
	if (zone == nullptr)
	{
		return false;
	}
	for (const FCoord& coord : zone->cells)
	{
		const FSpot spot{zone->layer, coord.x, coord.y};
		if (GetUnitAt(spot) != 0)
		{
			occupied.push_back(spot);
		}
		else if (IsOpenGround(spot) && !IsRestricted(spot, true))
		{
			freeCells.push_back(spot);
		}
	}
	return true;
}

bool FBattlefield::AddRestriction(const FRestrictedArea& area)
{
	if (area.id <= 0 || area.cells.empty() || mState->restrictions.contains(area.id) ||
		(!area.blocksDeployment && !area.blocksPosition))
	{
		return false;
	}
	for (const FCoord& coord : area.cells)
	{
		const FSpot spot{area.layer, coord.x, coord.y};
		if (!IsValid(spot) || (area.blocksPosition && GetUnitAt(spot) != 0))
		{
			return false;
		}
	}
	mState->restrictions.emplace(area.id, area);
	mState->IndexRestrictions();
	Publish(EBattlefieldChange::Restriction, static_cast<uint32>(area.id),
	        {area.layer, area.cells[0].x, area.cells[0].y});
	return true;
}

bool FBattlefield::RemoveRestriction(int32 id)
{
	if (mState->restrictions.erase(id) == 0)
	{
		return false;
	}
	mState->IndexRestrictions();
	Publish(EBattlefieldChange::Restriction, static_cast<uint32>(id), {});
	return true;
}

bool FBattlefield::IsRestricted(const FSpot& spot, bool forDeployment) const
{
	if (mState->restrictions.empty() || !IsValid(spot))
	{
		return false;
	}
	const FState::FLayer& layer = mState->layers[spot.layer];
	const uint8 mask = forDeployment ? FState::kNoPosition | FState::kNoDeployment : FState::kNoPosition;
	return (layer.closed[layer.Index(spot.x, spot.y)] & mask) != 0;
}

EDeployResult FBattlefield::CheckDeployment(const FUnitRecord& unit) const
{
	if (unit.id == 0 || GetUnit(unit.id) != nullptr || unit.footprint.empty() || unit.rotation < 0 ||
		unit.rotation > 3 || !(unit.height > 0.0f) || !std::isfinite(unit.height))
	{
		return EDeployResult::InvalidUnit;
	}
	// The same limit as CanOccupy, so a record is never accepted here and refused by RegisterUnit.
	const auto tooFar = [](int32 value) { return value < -0xFFFF || value > 0xFFFF; };
	if (tooFar(unit.origin.x) || tooFar(unit.origin.y) ||
		std::ranges::any_of(unit.footprint, [&](const FCoord& offset) { return tooFar(offset.x) || tooFar(offset.y); }))
	{
		return EDeployResult::OutOfBounds;
	}
	if (IsSplitByEdge(CellsOf(unit))) // the values are bounded now; outside cells are skipped
	{
		return EDeployResult::Impassable;
	}
	for (const FCoord& local : unit.footprint)
	{
		const FCoord offset = Rotate(local, unit.rotation);
		// 64 bit: the record is not trusted yet.
		const int64 x = static_cast<int64>(unit.origin.x) + offset.x;
		const int64 y = static_cast<int64>(unit.origin.y) + offset.y;
		if (x < 0 || x >= GetWidth() || y < 0 || y >= GetHeight() || unit.origin.layer < 0 ||
			unit.origin.layer >= GetLayerCount())
		{
			return EDeployResult::OutOfBounds;
		}
		const FSpot cell{unit.origin.layer, static_cast<int32>(x), static_cast<int32>(y)};
		if (!IsOpenGround(cell))
		{
			return EDeployResult::Impassable;
		}
		if (GetUnitAt(cell) != 0 || GetReservation(cell) != 0 || Collides(cell, 0.0f, unit.height))
		{
			return EDeployResult::Occupied;
		}
		if (IsRestricted(cell, true))
		{
			return EDeployResult::Restricted;
		}
		const std::vector<int32> zones = GetZonesAt(cell);
		if (std::ranges::none_of(zones, [&](int32 id) { return HasFlag(GetZone(id)->teams, unit.team); }))
		{
			return EDeployResult::OutsideZone;
		}
	}
	return EDeployResult::Ok;
}

bool FBattlefield::Deploy(const FUnitRecord& unit)
{
	return CheckDeployment(unit) == EDeployResult::Ok && RegisterUnit(unit);
}
