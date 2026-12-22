// Heights, movement and sight of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>
#include <queue>

const FHeightMap* FBattlefield::GetHeights(int32 layer) const
{
	return layer >= 0 && layer < GetLayerCount() ? &mState->layers[layer].heights : nullptr;
}

bool FBattlefield::SetHeights(int32 layer, const FHeightMap& heights)
{
	if (layer < 0 || layer >= GetLayerCount() || heights.GetWidth() != GetWidth() ||
		heights.GetHeight() != GetHeight())
	{
		return false;
	}
	mState->layers[layer].heights = heights;
	Publish(EBattlefieldChange::Height, 0, {layer, 0, 0});
	return true;
}

bool FBattlefield::CommitTerrain(int32 layer, FTerrainEditSession& session, FTerrainHistory* history)
{
	const FHeightMap* current = GetHeights(layer);
	if (current == nullptr || !CheckTerrain(layer, session.GetPreview()).empty())
	{
		return false;
	}
	FHeightMap heights = *current;
	if (!session.Commit(heights, history))
	{
		return false;
	}
	// SetHeights cannot fail here: same layer, same size. A clean session changes nothing and says nothing.
	return heights.GetCorners() == current->GetCorners() || SetHeights(layer, heights);
}

bool FBattlefield::UndoTerrain(int32 layer, FTerrainHistory& history)
{
	const FHeightMap* current = GetHeights(layer);
	if (current == nullptr)
	{
		return false;
	}
	FHeightMap heights = *current;
	if (!history.Undo(heights))
	{
		return false;
	}
	if (!CheckTerrain(layer, heights).empty())
	{
		history.Redo(heights); // put the step back
		return false;
	}
	return SetHeights(layer, heights);
}

bool FBattlefield::RedoTerrain(int32 layer, FTerrainHistory& history)
{
	const FHeightMap* current = GetHeights(layer);
	if (current == nullptr)
	{
		return false;
	}
	FHeightMap heights = *current;
	if (!history.Redo(heights))
	{
		return false;
	}
	if (!CheckTerrain(layer, heights).empty())
	{
		history.Undo(heights);
		return false;
	}
	return SetHeights(layer, heights);
}

float FBattlefield::GetElevation(const FSpot& spot) const
{
	if (!IsValid(spot))
	{
		return 0.0f;
	}
	const FState::FLayer& layer = mState->layers[spot.layer];
	return layer.baseHeight + layer.heights.GetCellHeight(spot.x, spot.y);
}

float FBattlefield::GetElevationDelta(const FSpot& from, const FSpot& to) const
{
	return GetElevation(from) - GetElevation(to);
}

float FBattlefield::GetUnitElevationDelta(uint32 a, uint32 b) const
{
	const FUnitRecord* first = GetUnit(a);
	const FUnitRecord* second = GetUnit(b);
	return first && second ? GetElevationDelta(first->origin, second->origin) : 0.0f;
}

float FBattlefield::StepCost(const FUnitRecord& unit, const FSpot& destination, const FMoveRules& rules,
                             std::vector<FSpot>& cells) const
{
	const FSpot& origin = unit.origin;
	const int32 dx = destination.x - origin.x;
	const int32 dy = destination.y - origin.y;
	float linkCost = -1.0f;
	for (const FState::FExit& exit : mState->ExitsFrom(origin))
	{
		if (exit.to == destination && (linkCost < 0.0f || exit.cost < linkCost))
		{
			linkCost = exit.cost;
		}
	}
	if (linkCost >= 0.0f)
	{
		// A link replaces the walking rules (height, edges): the stairs take care of them. Difficult ground where
		// the unit arrives is still paid.
		CellsAt(unit, destination, cells);
		return FitsCells(unit.id, unit.height, cells) ? linkCost + static_cast<float>(GroundWeight(cells)) : -1.0f;
	}
	if (destination.layer != origin.layer ||
		!FGridShapes::AreNeighbours(origin.Coord(), destination.Coord(), rules.adjacency))
	{
		return -1.0f;
	}
	if (dx != 0 && dy != 0)
	{
		for (const FSpot& side : {FSpot{origin.layer, origin.x + dx, origin.y},
		                          FSpot{origin.layer, origin.x, origin.y + dy}})
		{
			CellsAt(unit, side, cells);
			if (!FitsCells(unit.id, unit.height, cells))
			{
				return -1.0f;
			}
		}
	}
	CellsAt(unit, destination, cells);
	if (!FitsCells(unit.id, unit.height, cells))
	{
		return -1.0f;
	}
	// Every cell of the footprint obeys the height rules; the worst one sets the price.
	const FState::FLayer& layer = mState->layers[origin.layer];
	float rise = 0.0f;
	for (const FSpot& cell : cells)
	{
		if (EdgesBlock({cell.layer, cell.x - dx, cell.y - dy}, cell, false))
		{
			return -1.0f;
		}
		const float change = GetElevation(cell) - GetElevation({cell.layer, cell.x - dx, cell.y - dy});
		if (change > rules.maxStepUp || -change > rules.maxDrop ||
			layer.heights.GetCellSlope(cell.x, cell.y, rules.tileSize) > rules.maxSlope)
		{
			return -1.0f;
		}
		rise = std::max(rise, change);
	}
	return 1.0f + static_cast<float>(GroundWeight(cells)) + std::max(0.0f, rules.climbCost) * rise;
}

int32 FBattlefield::GroundWeight(const std::vector<FSpot>& cells) const
{
	int32 weight = 0;
	for (const FSpot& cell : cells)
	{
		int32 extra = 0;
		for (const int32 id : GetObjectsAt(cell))
		{
			extra = std::max<int32>(extra, GetObject(id)->extraCost);
		}
		weight = std::max<int32>(weight, mState->layers[cell.layer].grid.TryGetTile(cell.x, cell.y)->weight + extra);
	}
	return weight;
}

bool FBattlefield::CanStep(uint32 unitId, const FSpot& destination, const FMoveRules& rules) const
{
	const FUnitRecord* unit = GetUnit(unitId);
	std::vector<FSpot> cells;
	return unit && IsValid(destination) && StepCost(*unit, destination, rules, cells) >= 0.0f;
}

void FBattlefield::Search(const FUnitRecord& unit, const FMoveRules& rules, float maxCost, const FSpot* goal,
                          std::unordered_map<uint64, FSearchNode>& nodes) const
{
	const auto key = [this](const FSpot& spot) { return SearchKey(spot); };
	const size_t cellCount = static_cast<size_t>(GetWidth()) * GetHeight();
	nodes.reserve(std::min<size_t>(cellCount, goal ? cellCount : 1024));
	std::vector<FSpot> cells;
	using FOpen = std::pair<float, uint64>;
	std::priority_queue<FOpen, std::vector<FOpen>, std::greater<>> open;
	nodes[key(unit.origin)] = {unit.origin, unit.origin, 0.0f, false};
	open.emplace(0.0f, key(unit.origin));
	FUnitRecord at = unit;
	std::vector<FSpot> next;
	while (!open.empty())
	{
		const uint64 current = open.top().second;
		open.pop();
		FSearchNode& node = nodes[current];
		if (node.done)
		{
			continue;
		}
		node.done = true;
		at.origin = node.spot;
		const float cost = node.cost;
		if (goal && at.origin == *goal)
		{
			return;
		}
		GetNeighbours(at.origin, rules.adjacency, next);
		for (const FState::FExit& exit : mState->ExitsFrom(at.origin))
		{
			next.push_back(exit.to);
		}
		for (const FSpot& spot : next)
		{
			// A settled spot cannot get cheaper, so skip the costly checks for it.
			const uint64 id = key(spot);
			const auto found = IsValid(spot) ? nodes.find(id) : nodes.end();
			if (found != nodes.end() && found->second.done)
			{
				continue;
			}
			const float step = StepCost(at, spot, rules, cells);
			if (step < 0.0f || cost + step > maxCost)
			{
				continue;
			}
			if (found == nodes.end() || cost + step < found->second.cost)
			{
				nodes[id] = {spot, at.origin, cost + step, false};
				open.emplace(cost + step, id);
			}
		}
	}
}

bool FBattlefield::FindPath(uint32 unitId, const FSpot& goal, const FMoveRules& rules, FPathResult& out,
                            float maxCost) const
{
	out = {};
	const FUnitRecord* unit = GetUnit(unitId);
	if (unit == nullptr || !IsValid(goal) || std::isnan(maxCost))
	{
		return false;
	}
	std::unordered_map<uint64, FSearchNode> nodes;
	Search(*unit, rules, maxCost, &goal, nodes);
	const auto found = nodes.find(SearchKey(goal));
	if (found == nodes.end() || !found->second.done)
	{
		return false;
	}
	out.cost = found->second.cost;
	FSearchNode node = found->second;
	out.spots.push_back(node.spot);
	while (node.spot != unit->origin)
	{
		node = nodes.at(SearchKey(node.parent));
		out.spots.push_back(node.spot);
	}
	std::ranges::reverse(out.spots);
	return true;
}

void FBattlefield::GetReachable(uint32 unitId, float budget, const FMoveRules& rules, std::vector<FSpot>& out) const
{
	out.clear();
	const FUnitRecord* unit = GetUnit(unitId);
	if (unit == nullptr || !(budget >= 0.0f)) // also refuses NaN
	{
		return;
	}
	std::unordered_map<uint64, FSearchNode> nodes;
	Search(*unit, rules, budget, nullptr, nodes);
	std::vector<std::pair<uint64, FSpot>> found;
	found.reserve(nodes.size());
	for (const auto& entry : nodes)
	{
		found.emplace_back(entry.first, entry.second.spot);
	}
	// Layer, then row, then column.
	std::ranges::sort(found, {}, &std::pair<uint64, FSpot>::first);
	for (const auto& entry : found)
	{
		out.push_back(entry.second);
	}
}

std::vector<FSpot> FBattlefield::GetSightBlockers(const FSpot& from, const FSpot& to, float eyeHeight,
                                                  float targetHeight) const
{
	return SightBlockers(from, to, eyeHeight, targetHeight, false);
}

std::vector<FSpot> FBattlefield::SightBlockers(const FSpot& from, const FSpot& to, float eyeHeight,
                                               float targetHeight, bool firstOnly) const
{
	std::vector<FSpot> blockers;
	if (!IsValid(from) || !IsValid(to) || from.layer != to.layer || !std::isfinite(eyeHeight) ||
		!std::isfinite(targetHeight))
	{
		return blockers;
	}
	const auto report = [&](const FCoord& cell)
	{
		const FSpot spot{from.layer, cell.x, cell.y};
		if (std::ranges::find(blockers, spot) == blockers.end())
		{
			blockers.push_back(spot);
		}
	};
	const FState::FLayer& layer = mState->layers[from.layer];
	const float start = GetElevation(from) + eyeHeight;
	const float end = GetElevation(to) + targetHeight;
	const float dx = static_cast<float>(to.x - from.x);
	const float dy = static_cast<float>(to.y - from.y);
	const float lengthSquared = dx * dx + dy * dy;
	// Does this cell reach above the line where the line passes it?
	const auto blocks = [&](const FCoord& cell)
	{
		// A hole in a raised floor is open air.
		if (!HasSurface({from.layer, cell.x, cell.y}))
		{
			return false;
		}
		const float t = lengthSquared > 0.0f
			                ? ((cell.x - from.x) * dx + (cell.y - from.y) * dy) / lengthSquared
			                : 0.0f;
		const float line = start + (end - start) * std::clamp(t, 0.0f, 1.0f);
		const float ground = layer.baseHeight + layer.heights.GetCellHeight(cell.x, cell.y);
		constexpr float kEpsilon = 1.0e-4f;
		if (ground > line + kEpsilon)
		{
			return true;
		}
		for (const int32 id : GetObjectsAt({from.layer, cell.x, cell.y}))
		{
			const FEnvironmentObject& object = *GetObject(id);
			const float bottom = ground + object.zOffset;
			// Endpoint cells are never asked about, so an object does not hide whoever stands with it.
			if (object.blocksSight && bottom <= line + kEpsilon && bottom + object.height > line + kEpsilon)
			{
				return true;
			}
		}
		if (!layer.grid.BlocksSight(cell.x, cell.y))
		{
			return false;
		}
		const FTerrainType* type = FindTerrain(layer.grid.GetTileTag(cell.x, cell.y));
		return !type || type->sightHeight <= 0.0f || ground + type->sightHeight > line + kEpsilon;
	};

	std::vector<FCoord> cells;
	layer.grid.GetTilesOnLine(from.Coord(), to.Coord(), cells);
	for (const FCoord& cell : cells)
	{
		if (blocks(cell))
		{
			report(cell);
			if (firstOnly)
			{
				return blockers;
			}
		}
	}
	// Where the line leaves a tile through a corner, the two side tiles squeeze it.
	cells.insert(cells.begin(), from.Coord());
	cells.push_back(to.Coord());
	for (size_t i = 1; i < cells.size(); ++i)
	{
		const FCoord a = cells[i - 1];
		const FCoord b = cells[i];
		if (EdgesBlock({from.layer, a.x, a.y}, {from.layer, b.x, b.y}, true))
		{
			report(b);
		}
		if (a.x != b.x && a.y != b.y && blocks({a.x, b.y}) && blocks({b.x, a.y}))
		{
			report({a.x, b.y});
			report({b.x, a.y});
		}
	}
	return blockers;
}

bool FBattlefield::HasLineOfSight(const FSpot& from, const FSpot& to, float eyeHeight, float targetHeight) const
{
	return IsValid(from) && IsValid(to) && from.layer == to.layer && std::isfinite(eyeHeight) &&
		std::isfinite(targetHeight) && SightBlockers(from, to, eyeHeight, targetHeight, true).empty();
}
