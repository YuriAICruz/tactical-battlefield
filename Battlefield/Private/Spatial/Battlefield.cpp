#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace
{
	// Smallest distance between two cells on the same layer; -1 when there is no such pair.
	double MinDistance(const std::vector<FSpot>& a, const std::vector<FSpot>& b, EDistanceMetric metric)
	{
		double best = -1.0;
		for (const FSpot& first : a)
		{
			for (const FSpot& second : b)
			{
				if (first.layer != second.layer)
				{
					continue;
				}
				const double distance = FGridShapes::Distance(first.Coord(), second.Coord(), metric);
				if (best < 0.0 || distance < best)
				{
					best = distance;
				}
			}
		}
		return best;
	}
}

FBattlefield::FBattlefield() :
	mState(std::make_unique<FState>())
{
	mState->layers.emplace_back(static_cast<uint16>(0), static_cast<uint16>(0));
	MarkInitialState();
}

FBattlefield::FBattlefield(const FGrid& grid) :
	mState(std::make_unique<FState>())
{
	FState::FLayer& layer = mState->layers.emplace_back(grid.GetWidth(), grid.GetHeight());
	for (int32 y = 0; y < grid.GetHeight(); ++y)
	{
		for (int32 x = 0; x < grid.GetWidth(); ++x)
		{
			const FGrid::FTileData* tile = grid.TryGetTile(x, y);
			layer.grid.SetTile(x, y, tile->weight, tile->tag);
			layer.grid.SetTileBlocksSight(x, y, tile->blocksSight);
			// Every tag of the grid becomes a known terrain, described by the first cell that has it.
			mState->terrainTypes.try_emplace(tile->tag, FTerrainType{tile->tag, "", tile->weight, tile->blocksSight});
		}
	}
	MarkInitialState();
}

FBattlefield::FBattlefield(const FBattlefield& other) :
	mState(std::make_unique<FState>(*other.mState)),
	mInitial(std::make_unique<FState>(*other.mInitial))
{
}

FBattlefield& FBattlefield::operator=(const FBattlefield& other)
{
	if (this != &other)
	{
		// Both copies are made before either is replaced, so a failed allocation changes nothing.
		auto state = std::make_unique<FState>(*other.mState);
		auto initial = std::make_unique<FState>(*other.mInitial);
		mState = std::move(state);
		mInitial = std::move(initial);
		Publish(EBattlefieldChange::Reset, 0, {});
	}
	return *this;
}

FBattlefield::~FBattlefield() = default;

bool FBattlefield::Load(const FBattlefieldConfig& config, FBattlefield& out, std::string* error)
{
	const auto fail = [error](const std::string& message)
	{
		if (error)
		{
			*error = message;
		}
		return false;
	};

	FBattlefield field;
	field.mState->layers.clear();
	field.mState->layers.emplace_back(config.width, config.height);

	for (const FTerrainType& type : config.terrainTypes)
	{
		if (!field.DefineTerrain(type))
		{
			return fail("invalid terrain type");
		}
	}

	const size_t cells = static_cast<size_t>(config.width) * config.height;
	if (!config.terrain.empty() && config.terrain.size() != cells)
	{
		return fail("terrain size does not match the dimensions");
	}
	for (size_t i = 0; i < config.terrain.size(); ++i)
	{
		const FSpot spot{0, static_cast<int32>(i % config.width), static_cast<int32>(i / config.width)};
		if (!field.SetTerrain(spot, config.terrain[i]))
		{
			return fail("unknown terrain id " + std::to_string(config.terrain[i]));
		}
	}
	FHeightMap heights(config.width, config.height);
	if (!heights.SetStepSize(config.heightStep) ||
		(!config.corners.empty() && !heights.SetCorners(config.corners)))
	{
		return fail("height data does not match the dimensions");
	}
	if (!field.SetHeights(0, heights))
	{
		return fail("height data does not match the dimensions");
	}
	for (const FLayerConfig& layer : config.layers)
	{
		if (field.AddLayer(layer) < 0)
		{
			return fail("layer " + layer.name + " is invalid");
		}
	}
	for (const FLayerLink& link : config.links)
	{
		if (!field.AddLink(link))
		{
			return fail("a link is invalid");
		}
	}
	field.SetZoneOverlapRule(config.zoneOverlap);
	for (const FDeploymentZone& zone : config.zones)
	{
		if (!field.AddZone(zone))
		{
			return fail("zone " + std::to_string(zone.id) + " is invalid");
		}
	}
	for (const FRestrictedArea& area : config.restrictions)
	{
		if (!field.AddRestriction(area))
		{
			return fail("restricted area " + std::to_string(area.id) + " is invalid");
		}
	}
	for (const FEdgeRecord& edge : config.edges)
	{
		if (!field.SetEdge(edge.spot, edge.side, edge.kind))
		{
			return fail("an edge is outside the battlefield");
		}
	}
	for (const FEnvironmentObject& object : config.objects)
	{
		if (!field.AddObject(object))
		{
			return fail("object " + std::to_string(object.id) + " cannot be placed");
		}
	}
	for (const FUnitRecord& unit : config.units)
	{
		if (!field.RegisterUnit(unit))
		{
			return fail("unit " + std::to_string(unit.id) + " cannot be placed");
		}
	}

	field.MarkInitialState();
	out = field;
	return true;
}

uint16 FBattlefield::GetWidth() const
{
	return mState->layers.front().grid.GetWidth();
}

uint16 FBattlefield::GetHeight() const
{
	return mState->layers.front().grid.GetHeight();
}

int32 FBattlefield::GetLayerCount() const
{
	return static_cast<int32>(mState->layers.size());
}

bool FBattlefield::IsValid(const FSpot& spot) const
{
	return spot.layer >= 0 && spot.layer < GetLayerCount() &&
		mState->layers[spot.layer].grid.IsValid(spot.x, spot.y);
}

const FGrid* FBattlefield::GetGrid(int32 layer) const
{
	return layer >= 0 && layer < GetLayerCount() ? &mState->layers[layer].grid : nullptr;
}

bool FBattlefield::Validate(std::vector<std::string>& problems) const
{
	const size_t before = problems.size();
	for (int32 index = 0; index < GetLayerCount(); ++index)
	{
		const FState::FLayer& layer = mState->layers[index];
		if (layer.grid.GetWidth() != GetWidth() || layer.grid.GetHeight() != GetHeight())
		{
			problems.push_back("layer " + std::to_string(index) + " has other dimensions");
			continue;
		}
		for (int32 y = 0; y < GetHeight(); ++y)
		{
			for (int32 x = 0; x < GetWidth(); ++x)
			{
				const size_t i = layer.Index(x, y);
				const std::string where = "cell " + std::to_string(x) + "," + std::to_string(y);
				if (!mState->terrainTypes.contains(layer.grid.GetTileTag(x, y)))
				{
					problems.push_back(where + " has an unknown terrain");
				}
				const uint32 id = layer.occupant[i];
				if (id != 0)
				{
					const std::vector<FSpot> held = GetUnitCells(id);
					if (std::ranges::find(held, FSpot{index, x, y}) == held.end())
					{
						problems.push_back(where + " holds a stale unit " + std::to_string(id));
					}
				}
			}
		}
	}
	for (int32 index = 0; index < GetLayerCount(); ++index)
	{
		for (const auto& [cellIndex, ids] : mState->layers[index].objectCells)
		{
			const FSpot cell{index, static_cast<int32>(cellIndex % GetWidth()),
			                 static_cast<int32>(cellIndex / GetWidth())};
			for (const int32 id : ids)
			{
				const FEnvironmentObject* object = GetObject(id);
				const std::vector<FSpot> held = object ? CellsOf(*object) : std::vector<FSpot>{};
				if (std::ranges::find(held, cell) == held.end())
				{
					problems.push_back("a cell holds a stale object " + std::to_string(id));
				}
			}
		}
	}
	for (const auto& [id, object] : mState->objects)
	{
		for (const FSpot& cell : CellsOf(object))
		{
			const std::vector<int32> here = GetObjectsAt(cell);
			if (std::ranges::find(here, id) == here.end())
			{
				problems.push_back("object " + std::to_string(id) + " is not where it says");
				break;
			}
		}
	}
	for (const auto& [key, holder] : mState->reserved)
	{
		const FSpot cell{std::get<0>(key), std::get<1>(key), std::get<2>(key)};
		const uint32 occupant = GetUnitAt(cell);
		if (!GetUnit(holder) || !IsValid(cell) || (occupant != 0 && occupant != holder))
		{
			problems.push_back("a reservation of unit " + std::to_string(holder) + " is invalid");
		}
	}
	for (const auto& [id, unit] : mState->units)
	{
		for (const FSpot& cell : CellsOf(unit))
		{
			if (!IsValid(cell) || GetUnitAt(cell) != id)
			{
				problems.push_back("unit " + std::to_string(id) + " is not where it says");
				break;
			}
		}
	}
	return problems.size() == before;
}

void FBattlefield::MarkInitialState()
{
	if (mTransactionDepth > 0)
	{
		return;
	}
	mInitial = std::make_unique<FState>(*mState);
}

void FBattlefield::Reset()
{
	mState = std::make_unique<FState>(*mInitial);
	Publish(EBattlefieldChange::Reset, 0, {});
}

bool FBattlefield::DefineTerrain(const FTerrainType& type)
{
	if (type.id < 0)
	{
		return false;
	}
	mState->terrainTypes[type.id] = type;
	for (int32 index = 0; index < GetLayerCount(); ++index)
	{
		for (int32 y = 0; y < GetHeight(); ++y)
		{
			for (int32 x = 0; x < GetWidth(); ++x)
			{
				if (mState->layers[index].grid.GetTileTag(x, y) == type.id)
				{
					ApplyTerrain({index, x, y}, type);
					Publish(EBattlefieldChange::Terrain, 0, {index, x, y});
				}
			}
		}
	}
	return true;
}

const FTerrainType* FBattlefield::FindTerrain(int32 id) const
{
	const auto found = mState->terrainTypes.find(id);
	return found == mState->terrainTypes.end() ? nullptr : &found->second;
}

void FBattlefield::ApplyTerrain(const FSpot& spot, const FTerrainType& type)
{
	FState::FLayer& layer = mState->layers[spot.layer];
	layer.grid.SetTile(spot.x, spot.y, type.moveWeight, type.id);
	layer.grid.SetTileBlocksSight(spot.x, spot.y, type.blocksSight);
}

bool FBattlefield::SetTerrain(const FSpot& spot, int32 terrainId)
{
	const FTerrainType* type = FindTerrain(terrainId);
	if (type == nullptr || !IsValid(spot))
	{
		return false;
	}
	ApplyTerrain(spot, *type);
	Publish(EBattlefieldChange::Terrain, 0, spot);
	return true;
}

int32 FBattlefield::GetTerrain(const FSpot& spot) const
{
	return IsValid(spot) ? mState->layers[spot.layer].grid.GetTileTag(spot.x, spot.y) : 0;
}

std::vector<FSpot> FBattlefield::CellsOf(const FUnitRecord& unit)
{
	std::vector<FSpot> cells;
	cells.reserve(unit.footprint.size());
	for (const FCoord& offset : unit.footprint)
	{
		const FCoord turned = Rotate(offset, unit.rotation);
		cells.push_back({unit.origin.layer, unit.origin.x + turned.x, unit.origin.y + turned.y});
	}
	return cells;
}

bool FBattlefield::IsSplitByEdge(const std::vector<FSpot>& body) const
{
	// Only the sides the body's cells share with each other.
	for (const FSpot& cell : body)
	{
		for (const FSpot& other : body)
		{
			if (std::abs(other.x - cell.x) + std::abs(other.y - cell.y) == 1 && IsValid(cell) && IsValid(other) &&
				EdgesBlock(cell, other, false))
			{
				return true;
			}
		}
	}
	return false;
}

bool FBattlefield::CanOccupy(const FUnitRecord& unit) const
{
	// Far-out values are refused before CellsOf adds them up, so the sums cannot overflow.
	const auto tooFar = [](int32 value) { return value < -0xFFFF || value > 0xFFFF; };
	if (unit.footprint.empty() || unit.rotation < 0 || unit.rotation > 3 || !(unit.height > 0.0f) ||
		!std::isfinite(unit.height) ||
		tooFar(unit.origin.x) || tooFar(unit.origin.y) ||
		std::ranges::any_of(unit.footprint, [&](const FCoord& offset) { return tooFar(offset.x) || tooFar(offset.y); }))
	{
		return false;
	}
	return FitsCells(unit.id, unit.height, CellsOf(unit));
}

void FBattlefield::CellsAt(const FUnitRecord& unit, const FSpot& origin, std::vector<FSpot>& out)
{
	out.clear();
	for (const FCoord& offset : unit.footprint)
	{
		const FCoord turned = Rotate(offset, unit.rotation);
		out.push_back({origin.layer, origin.x + turned.x, origin.y + turned.y});
	}
}

bool FBattlefield::FitsCells(uint32 unitId, float height, const std::vector<FSpot>& cells) const
{
	if (!mState->edges.empty() && IsSplitByEdge(cells))
	{
		return false;
	}
	for (const FSpot& cell : cells)
	{
		if (!IsOpenGround(cell) || IsRestricted(cell, false))
		{
			return false;
		}
		const uint32 holder = GetReservation(cell);
		if (holder != 0 && holder != unitId)
		{
			return false;
		}
		// One unit per cell, whatever the heights; blocking objects only when they share vertical space.
		const uint32 occupant = GetUnitAt(cell);
		if ((occupant != 0 && occupant != unitId) || Collides(cell, 0.0f, height, unitId))
		{
			return false;
		}
	}
	return true;
}

bool FBattlefield::RegisterUnit(const FUnitRecord& unit)
{
	if (unit.id == 0 || mState->units.contains(unit.id) || !CanOccupy(unit))
	{
		return false;
	}
	for (const FSpot& cell : CellsOf(unit))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = unit.id;
	}
	mState->units.emplace(unit.id, unit);
	Publish(EBattlefieldChange::UnitRegistered, unit.id, unit.origin);
	return true;
}

bool FBattlefield::RemoveUnit(uint32 id)
{
	const auto found = mState->units.find(id);
	if (found == mState->units.end())
	{
		return false;
	}
	const FSpot origin = found->second.origin;
	for (const FSpot& cell : CellsOf(found->second))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = 0;
	}
	mState->units.erase(found);
	mState->moveRules.erase(id);
	std::erase_if(mState->reserved, [id](const auto& entry) { return entry.second == id; });
	Publish(EBattlefieldChange::UnitRemoved, id, origin);
	return true;
}

bool FBattlefield::MoveUnit(uint32 id, const FSpot& destination)
{
	const auto found = mState->units.find(id);
	if (found == mState->units.end())
	{
		return false;
	}
	FUnitRecord moved = found->second;
	moved.origin = destination;
	if (!CanOccupy(moved))
	{
		return false;
	}
	for (const FSpot& cell : CellsOf(found->second))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = 0;
	}
	for (const FSpot& cell : CellsOf(moved))
	{
		FState::FLayer& layer = mState->layers[cell.layer];
		layer.occupant[layer.Index(cell.x, cell.y)] = id;
	}
	found->second = moved;
	Publish(EBattlefieldChange::UnitMoved, id, destination);
	return true;
}

const FUnitRecord* FBattlefield::GetUnit(uint32 id) const
{
	const auto found = mState->units.find(id);
	return found == mState->units.end() ? nullptr : &found->second;
}

std::vector<uint32> FBattlefield::GetUnitIds() const
{
	std::vector<uint32> ids;
	ids.reserve(mState->units.size());
	for (const auto& entry : mState->units)
	{
		ids.push_back(entry.first);
	}
	return ids;
}

uint32 FBattlefield::GetUnitAt(const FSpot& spot) const
{
	if (!IsValid(spot))
	{
		return 0;
	}
	const FState::FLayer& layer = mState->layers[spot.layer];
	return layer.occupant[layer.Index(spot.x, spot.y)];
}

std::vector<FSpot> FBattlefield::GetUnitCells(uint32 id) const
{
	const FUnitRecord* unit = GetUnit(id);
	return unit ? CellsOf(*unit) : std::vector<FSpot>{};
}

void FBattlefield::GetNeighbours(const FSpot& spot, EAdjacency adjacency, std::vector<FSpot>& out) const
{
	out.clear();
	if (!IsValid(spot))
	{
		return;
	}
	static thread_local std::vector<FCoord> coords; // reused: this runs for every step of a path search
	coords.clear();
	FGridShapes::Neighbours(mState->layers[spot.layer].grid, spot.Coord(), adjacency, coords);
	for (const FCoord& coord : coords)
	{
		out.push_back({spot.layer, coord.x, coord.y});
	}
}

void FBattlefield::GetArea(int32 layer, const std::vector<FCoord>& cells, FRegionReport& out) const
{
	out = {};
	std::set<uint32> units;
	std::set<int32> terrain;
	std::set<int32> objects;
	for (const FCoord& coord : cells)
	{
		const FSpot spot{layer, coord.x, coord.y};
		if (!IsValid(spot))
		{
			continue;
		}
		out.spots.push_back(spot);
		terrain.insert(GetTerrain(spot));
		if (const uint32 id = GetUnitAt(spot))
		{
			units.insert(id);
		}
		for (const int32 id : GetObjectsAt(spot))
		{
			objects.insert(id);
		}
	}
	out.objects.assign(objects.begin(), objects.end());
	out.units.assign(units.begin(), units.end());
	out.terrainIds.assign(terrain.begin(), terrain.end());
}

void FBattlefield::GetRegion(int32 layer, const FCoord& a, const FCoord& b, FRegionReport& out) const
{
	std::vector<FCoord> cells;
	if (const FGrid* grid = GetGrid(layer))
	{
		FGridShapes::Rect(*grid, a, b, cells);
	}
	GetArea(layer, cells, out);
}

void FBattlefield::GetUnitsInRadius(const FSpot& center, int32 radius, EDistanceMetric metric,
                                    std::vector<uint32>& out) const
{
	std::vector<FCoord> cells;
	if (const FGrid* grid = GetGrid(center.layer))
	{
		FGridShapes::Radius(*grid, center.Coord(), radius, metric, cells);
	}
	FRegionReport report;
	GetArea(center.layer, cells, report);
	out = std::move(report.units);
}

void FBattlefield::GetNearestUnits(const FSpot& from, int32 count, EDistanceMetric metric, ETeams teams,
                                   std::vector<uint32>& out) const
{
	out.clear();
	std::vector<std::pair<double, uint32>> found;
	for (const auto& [id, unit] : mState->units)
	{
		if (unit.origin.layer != from.layer || !HasFlag(teams, unit.team))
		{
			continue;
		}
		found.emplace_back(MinDistance({from}, CellsOf(unit), metric), id);
	}
	std::ranges::sort(found);
	for (size_t i = 0; i < found.size() && static_cast<int32>(i) < count; ++i)
	{
		out.push_back(found[i].second);
	}
}

double FBattlefield::GetUnitDistance(uint32 a, uint32 b, EDistanceMetric metric) const
{
	return MinDistance(GetUnitCells(a), GetUnitCells(b), metric);
}

bool FBattlefield::AreAdjacent(uint32 a, uint32 b, EAdjacency adjacency) const
{
	return a != b && GetUnitDistance(a, b, FGridShapes::AdjacencyMetric(adjacency)) == 1.0;
}

bool FBattlefield::AreAligned(uint32 a, uint32 b) const
{
	for (const FSpot& first : GetUnitCells(a))
	{
		for (const FSpot& second : GetUnitCells(b))
		{
			const int32 dx = std::abs(first.x - second.x);
			const int32 dy = std::abs(first.y - second.y);
			if (a != b && first.layer == second.layer && (dx == 0 || dy == 0 || dx == dy))
			{
				return true;
			}
		}
	}
	return false;
}

bool FBattlefield::Overlaps(uint32 id, const std::vector<FSpot>& cells) const
{
	for (const FSpot& own : GetUnitCells(id))
	{
		if (std::ranges::find(cells, own) != cells.end())
		{
			return true;
		}
	}
	return false;
}

int32 FBattlefield::Subscribe(FListener listener)
{
	const int32 handle = mNextListener++;
	mListeners.emplace(handle, std::move(listener));
	return handle;
}

void FBattlefield::Unsubscribe(int32 handle)
{
	mListeners.erase(handle);
}

void FBattlefield::Publish(EBattlefieldChange type, uint32 id, const FSpot& spot) const
{
	if (mTransactionDepth > 0)
	{
		mPending.push_back({type, id, spot});
		return;
	}
	Notify({type, id, spot});
}

void FBattlefield::Notify(const FBattlefieldChange& change) const
{
	if (mListeners.empty())
	{
		return;
	}
	// Copy: a listener may unsubscribe itself while it runs.
	const std::map<int32, FListener> listeners = mListeners;
	for (const auto& entry : listeners)
	{
		if (entry.second)
		{
			entry.second(change);
		}
	}
}
