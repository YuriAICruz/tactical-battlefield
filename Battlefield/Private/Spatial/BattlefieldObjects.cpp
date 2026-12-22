// Orientation, environment objects and vertical occupancy of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>

FBattlefield::FCoord FBattlefield::Rotate(const FCoord& offset, int32 rotation)
{
	switch (rotation & 3)
	{
	case 1:
		return {-offset.y, offset.x};
	case 2:
		return {-offset.x, -offset.y};
	case 3:
		return {offset.y, -offset.x};
	default:
		return offset;
	}
}

bool FBattlefield::RotateUnit(uint32 id, int32 rotation)
{
	const auto found = mState->units.find(id);
	if (found == mState->units.end() || rotation < 0 || rotation > 3)
	{
		return false;
	}
	FUnitRecord turned = found->second;
	turned.rotation = rotation;
	if (!CanOccupy(turned))
	{
		return false;
	}
	for (const FSpot& cell : CellsOf(found->second))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = 0;
	}
	for (const FSpot& cell : CellsOf(turned))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = id;
	}
	found->second = turned;
	Publish(EBattlefieldChange::UnitMoved, id, turned.origin);
	return true;
}

std::vector<FSpot> FBattlefield::CellsOf(const FEnvironmentObject& object)
{
	std::vector<FSpot> cells;
	cells.reserve(object.footprint.size());
	for (const FCoord& offset : object.footprint)
	{
		const FCoord turned = Rotate(offset, object.rotation);
		cells.push_back({object.origin.layer, object.origin.x + turned.x, object.origin.y + turned.y});
	}
	return cells;
}

bool FBattlefield::Collides(const FSpot& spot, float bottom, float top, uint32 ignoreUnit,
                            int32 ignoreObject) const
{
	if (!IsValid(spot))
	{
		return false;
	}
	const auto overlaps = [bottom, top](float low, float high) { return bottom < high && low < top; };
	const uint32 unit = GetUnitAt(spot);
	if (unit != 0 && unit != ignoreUnit && overlaps(0.0f, GetUnit(unit)->height))
	{
		return true;
	}
	for (const int32 id : GetObjectsAt(spot))
	{
		const FEnvironmentObject* object = GetObject(id);
		if (object && id != ignoreObject && object->blocksMove &&
			overlaps(object->zOffset, object->zOffset + object->height))
		{
			return true;
		}
	}
	return false;
}

bool FBattlefield::CanPlace(const FEnvironmentObject& object) const
{
	const auto tooFar = [](int32 value) { return value < -0xFFFF || value > 0xFFFF; };
	if (object.id <= 0 || object.footprint.empty() || object.rotation < 0 || object.rotation > 3 ||
		object.extraCost < 0 || !(object.height > 0.0f) || !std::isfinite(object.height) ||
		!std::isfinite(object.zOffset) || !(object.maxSlope >= 0.0f) || tooFar(object.origin.x) || tooFar(object.origin.y) ||
		std::ranges::any_of(object.footprint, [&](const FCoord& c) { return tooFar(c.x) || tooFar(c.y); }))
	{
		return false;
	}
	for (const FSpot& cell : CellsOf(object))
	{
		if (!HasSurface(cell) || (object.blocksMove && GetReservation(cell) != 0) ||
			FState::IsTooSteep(*GetHeights(cell.layer), cell, object.maxSlope) ||
			(object.blocksMove && Collides(cell, object.zOffset, object.zOffset + object.height, 0, object.id)))
		{
			return false;
		}
	}
	return true;
}

void FBattlefield::IndexObject(const FEnvironmentObject& object, bool add)
{
	for (const FSpot& cell : CellsOf(object))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		std::vector<int32>& ids = layer.objectCells[layer.Index(cell.x, cell.y)];
		std::erase(ids, object.id);
		if (add)
		{
			ids.push_back(object.id);
		}
		else if (ids.empty())
		{
			layer.objectCells.erase(layer.Index(cell.x, cell.y));
		}
	}
}

bool FBattlefield::AddObject(const FEnvironmentObject& object)
{
	if (mState->objects.contains(object.id) || !CanPlace(object))
	{
		return false;
	}
	mState->objects.emplace(object.id, object);
	IndexObject(object, true);
	Publish(EBattlefieldChange::Object, static_cast<uint32>(object.id), object.origin);
	return true;
}

bool FBattlefield::MoveObject(int32 id, const FSpot& origin, int32 rotation)
{
	const auto found = mState->objects.find(id);
	if (found == mState->objects.end())
	{
		return false;
	}
	FEnvironmentObject moved = found->second;
	moved.origin = origin;
	moved.rotation = rotation;
	if (!CanPlace(moved))
	{
		return false;
	}
	IndexObject(found->second, false);
	found->second = moved;
	IndexObject(moved, true);
	Publish(EBattlefieldChange::Object, static_cast<uint32>(id), origin);
	return true;
}

bool FBattlefield::RemoveObject(int32 id)
{
	const auto found = mState->objects.find(id);
	if (found == mState->objects.end())
	{
		return false;
	}
	const FSpot origin = found->second.origin;
	IndexObject(found->second, false);
	mState->objects.erase(found);
	Publish(EBattlefieldChange::Object, static_cast<uint32>(id), origin);
	return true;
}

const FEnvironmentObject* FBattlefield::GetObject(int32 id) const
{
	const auto found = mState->objects.find(id);
	return found == mState->objects.end() ? nullptr : &found->second;
}

const std::vector<int32>& FBattlefield::GetObjectsAt(const FSpot& spot) const
{
	static const std::vector<int32> kNone;
	if (!IsValid(spot))
	{
		return kNone;
	}
	const FState::FLayer& layer = mState->layers[spot.layer];
	const auto found = layer.objectCells.find(layer.Index(spot.x, spot.y));
	return found == layer.objectCells.end() ? kNone : found->second;
}

std::vector<FOccupant> FBattlefield::GetOccupants(const FSpot& spot) const
{
	std::vector<FOccupant> occupants;
	if (const uint32 id = GetUnitAt(spot))
	{
		occupants.push_back({true, id, 0.0f, GetUnit(id)->height});
	}
	for (const int32 id : GetObjectsAt(spot))
	{
		const FEnvironmentObject& object = mState->objects.at(id);
		occupants.push_back({false, static_cast<uint32>(id), object.zOffset, object.zOffset + object.height});
	}
	std::ranges::stable_sort(occupants, {}, &FOccupant::bottom);
	return occupants;
}

bool FBattlefield::AreSane(const FMoveRules& rules)
{
	// A tile size of 0 would silently switch the slope limit off.
	return rules.tileSize > 0.0f && rules.maxStepUp >= 0.0f && rules.maxDrop >= 0.0f && rules.maxSlope >= 0.0f &&
		rules.maxSlope <= 90.0f && rules.climbCost >= 0.0f;
}

bool FBattlefield::SetMoveRules(uint32 unitId, const FMoveRules& rules)
{
	if (GetUnit(unitId) == nullptr || !AreSane(rules))
	{
		return false;
	}
	mState->moveRules[unitId] = rules;
	return true;
}

FMoveRules FBattlefield::GetMoveRules(uint32 unitId) const
{
	const auto found = mState->moveRules.find(unitId);
	return found == mState->moveRules.end() ? FMoveRules{} : found->second;
}

bool FBattlefield::FindPath(uint32 unitId, const FSpot& goal, FPathResult& out, float maxCost) const
{
	return FindPath(unitId, goal, GetMoveRules(unitId), out, maxCost);
}
