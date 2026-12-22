// Foundations, ramps, stairs and buildings of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace
{
	constexpr int32 kMaxBlend = 16;
	constexpr int32 kMaxFloors = 16;
	constexpr double kDegrees = 180.0 / 3.14159265358979323846;

	int16 StepsFor(const FHeightMap& heights, float baseHeight, float elevation)
	{
		const float steps = std::round((elevation - baseHeight) / heights.GetStepSize());
		return static_cast<int16>(std::clamp(steps, -32768.0f, 32767.0f));
	}

	std::set<std::pair<int32, int32>> CornerSet(const FHeightMap& heights, const std::vector<FBattlefield::FCoord>& cells)
	{
		std::set<std::pair<int32, int32>> corners;
		for (const FBattlefield::FCoord& corner : heights.CornersOf(cells))
		{
			corners.emplace(corner.x, corner.y);
		}
		return corners;
	}
}

std::vector<FTerrainIssue> FBattlefield::CheckStructures(int32 layer, const FHeightMap& heights) const
{
	std::vector<FTerrainIssue> issues;
	const float base = mState->layers[layer].baseHeight;
	for (const auto& [id, foundation] : mState->foundations)
	{
		if (foundation.layer != layer)
		{
			continue;
		}
		const int16 top = StepsFor(heights, base, foundation.elevation);
		for (const FCoord& corner : heights.CornersOf(foundation.cells))
		{
			const int16 steps = heights.GetCorner(corner.x, corner.y);
			if (foundation.terrain == EFoundationTerrain::Keep)
			{
				if (base + steps * heights.GetStepSize() > foundation.elevation + 1.0e-3f)
				{
					issues.push_back({ETerrainIssue::FoundationBuried, id});
					break;
				}
			}
			else if (steps != top)
			{
				issues.push_back({ETerrainIssue::FoundationBroken, id});
				break;
			}
		}
	}
	for (const auto& [id, ramp] : mState->ramps)
	{
		if (ramp.from.layer != layer && ramp.to.layer != layer)
		{
			continue;
		}
		const auto height = [&](const FSpot& spot)
		{
			return spot.layer == layer ? base + heights.GetCellHeight(spot.x, spot.y) : GetElevation(spot);
		};
		const double run = std::hypot(ramp.to.x - ramp.from.x, ramp.to.y - ramp.from.y);
		const double slope = std::atan2(std::fabs(height(ramp.to) - height(ramp.from)), run) * kDegrees;
		if (slope > ramp.maxSlope + 1.0e-3)
		{
			issues.push_back({ETerrainIssue::RampTooSteep, id});
		}
	}
	return issues;
}

void FBattlefield::LevelGround(const FFoundation& foundation)
{
	FState::FLayer& layer = mState->layers[foundation.layer];
	FHeightMap heights = layer.heights;
	const int16 top = StepsFor(heights, layer.baseHeight, foundation.elevation);
	const auto own = CornerSet(heights, foundation.cells);
	for (const auto& [x, y] : own)
	{
		heights.SetCorner(x, y, top);
	}
	if (foundation.terrain == EFoundationTerrain::LevelAndBlend)
	{
		// Corners other foundations rest on are left alone.
		std::set<std::pair<int32, int32>> held;
		for (const auto& [id, other] : mState->foundations)
		{
			if (id != foundation.id && other.layer == foundation.layer)
			{
				held.merge(CornerSet(heights, other.cells));
			}
		}
		// How far each corner near the foundation is from its nearest corner; `blend` is a true distance, so the
		// eased ground has rounded corners.
		std::map<std::pair<int32, int32>, double> rings;
		for (const auto& [x, y] : own)
		{
			for (int32 dy = -foundation.blend; dy <= foundation.blend; ++dy)
			{
				for (int32 dx = -foundation.blend; dx <= foundation.blend; ++dx)
				{
					const std::pair<int32, int32> at{x + dx, y + dy};
					if (!heights.IsCorner(at.first, at.second) || own.contains(at) || held.contains(at))
					{
						continue;
					}
					const double ring = std::hypot(dx, dy);
					if (ring > foundation.blend + 1.0e-9)
					{
						continue;
					}
					const auto [found, added] = rings.try_emplace(at, ring);
					found->second = std::min(found->second, ring);
				}
			}
		}
		for (const auto& [at, ring] : rings)
		{
			const float share = static_cast<float>((foundation.blend + 1 - ring) / (foundation.blend + 1));
			const int16 from = heights.GetCorner(at.first, at.second);
			heights.SetCorner(at.first, at.second,
			                  static_cast<int16>(std::lround(from + (top - from) * share)));
		}
	}
	if (heights.GetCorners() == layer.heights.GetCorners())
	{
		return;
	}
	auto& memory = mState->ground[foundation.id];
	for (int32 y = 0; y <= heights.GetHeight(); ++y)
	{
		for (int32 x = 0; x <= heights.GetWidth(); ++x)
		{
			const int16 before = layer.heights.GetCorner(x, y);
			const int16 after = heights.GetCorner(x, y);
			if (before != after)
			{
				memory[{x, y}] = {before, after};
			}
		}
	}
	SetHeights(foundation.layer, heights);
}

void FBattlefield::RestoreGround(const FFoundation& foundation)
{
	const auto found = mState->ground.find(foundation.id);
	if (found == mState->ground.end())
	{
		return;
	}
	FHeightMap heights = mState->layers[foundation.layer].heights;
	for (const auto& [at, change] : found->second)
	{
		// Ground changed since (an edit, another foundation) is left as it is.
		if (heights.GetCorner(at.first, at.second) != change.after)
		{
			continue;
		}
		// A corner another levelled foundation rests on stays; that one remembers the old ground from now on.
		const auto holder = std::ranges::find_if(mState->foundations, [&](const auto& entry)
		{
			const FFoundation& other = entry.second;
			return other.id != foundation.id && other.layer == foundation.layer &&
				other.terrain != EFoundationTerrain::Keep && CornerSet(heights, other.cells).contains(at);
		});
		if (holder != mState->foundations.end())
		{
			mState->ground[holder->first].try_emplace(at, change);
			continue;
		}
		heights.SetCorner(at.first, at.second, change.before);
	}
	mState->ground.erase(foundation.id);
	if (heights.GetCorners() != mState->layers[foundation.layer].heights.GetCorners())
	{
		SetHeights(foundation.layer, heights);
	}
}

bool FBattlefield::RemoveBuilding(int32 id)
{
	const auto found = mState->buildings.find(id);
	if (found == mState->buildings.end())
	{
		return false;
	}
	const std::set<int32> storeys(found->second.layers.begin(), found->second.layers.end());
	const auto upstairs = [&](int32 layer) { return storeys.contains(layer); };
	// Like a terrain edit, demolition moves nobody: the caller clears the upper floors first.
	const bool used =
		std::ranges::any_of(mState->units, [&](const auto& e) { return upstairs(e.second.origin.layer); }) ||
		std::ranges::any_of(mState->objects, [&](const auto& e) { return upstairs(e.second.origin.layer); }) ||
		std::ranges::any_of(mState->reserved, [&](const auto& e) { return upstairs(std::get<0>(e.first)); }) ||
		std::ranges::any_of(mState->zones, [&](const auto& e) { return upstairs(e.second.layer); }) ||
		std::ranges::any_of(mState->restrictions, [&](const auto& e) { return upstairs(e.second.layer); }) ||
		std::ranges::any_of(mState->foundations, [&](const auto& e) { return upstairs(e.second.layer); });
	if (used)
	{
		return false;
	}
	return Transact([&](FBattlefield& field)
	{
		FState& state = *field.mState;
		std::vector<int32> ramps;
		for (const auto& [rampId, ramp] : state.ramps)
		{
			if (upstairs(ramp.from.layer) || upstairs(ramp.to.layer))
			{
				ramps.push_back(rampId);
			}
		}
		for (const int32 rampId : ramps)
		{
			field.RemoveRamp(rampId);
		}
		std::erase_if(state.links, [&](const FLayerLink& link)
		{
			return upstairs(link.from.layer) || upstairs(link.to.layer);
		});
		state.IndexLinks();
		std::erase_if(state.walls, [&](const auto& entry)
		{
			return upstairs(entry.second.segments.front().spot.layer);
		});
		// The layer of an edge key is in its top bits (see EdgeKey).
		const auto keyUpstairs = [&](const auto& entry) { return upstairs(static_cast<int32>(entry.first >> 40)); };
		std::erase_if(state.wallSides, keyUpstairs);
		std::erase_if(state.edges, keyUpstairs);
		for (const int32 storey : storeys)
		{
			// Layer numbers stay stable: the emptied layer is kept and reused.
			FState::FLayer empty(field.GetWidth(), field.GetHeight());
			empty.name.clear();
			empty.surface.assign(empty.surface.size(), false);
			state.ReplaceLayer(storey, empty);
			state.freeLayers.insert(storey);
			field.Publish(EBattlefieldChange::Layer, 0, {storey, 0, 0});
		}
		state.buildings.erase(id);
		return field.RemoveFoundation(id);
	});
}

std::vector<FTerrainIssue> FBattlefield::CurrentIssues() const
{
	std::vector<FTerrainIssue> issues;
	for (int32 layer = 0; layer < GetLayerCount(); ++layer)
	{
		const std::vector<FTerrainIssue> found = CheckTerrain(layer, mState->layers[layer].heights);
		issues.insert(issues.end(), found.begin(), found.end());
	}
	return issues;
}

bool FBattlefield::BreaksNothing(const std::vector<FTerrainIssue>& before) const
{
	// Problems that were already there do not stop an unrelated change.
	return std::ranges::all_of(CurrentIssues(), [&](const FTerrainIssue& now)
	{
		return std::ranges::any_of(before, [&](const FTerrainIssue& old)
		{
			return old.kind == now.kind && old.id == now.id;
		});
	});
}

bool FBattlefield::AddFoundation(const FFoundation& foundation)
{
	if (foundation.id <= 0 || mState->foundations.contains(foundation.id) || foundation.layer < 0 ||
		foundation.layer >= GetLayerCount() || foundation.cells.empty() || !std::isfinite(foundation.elevation) ||
		foundation.blend < 1 || foundation.blend > kMaxBlend)
	{
		return false;
	}
	for (const FCoord& cell : foundation.cells)
	{
		const FSpot spot{foundation.layer, cell.x, cell.y};
		if (!IsOpenGround(spot) || IsFounded(spot) || IsInUse(spot))
		{
			return false;
		}
	}
	const std::vector<FTerrainIssue> before = CurrentIssues();
	return Transact([&](FBattlefield& field)
	{
		FFoundation placed = foundation;
		const FState::FLayer& layer = field.mState->layers[placed.layer];
		if (placed.terrain != EFoundationTerrain::Keep)
		{
			placed.elevation = layer.baseHeight +
				StepsFor(layer.heights, layer.baseHeight, placed.elevation) * layer.heights.GetStepSize();
		}
		field.mState->foundations.emplace(placed.id, placed);
		if (placed.terrain != EFoundationTerrain::Keep)
		{
			field.LevelGround(placed);
		}
		field.Publish(EBattlefieldChange::Structure, static_cast<uint32>(placed.id),
		              {placed.layer, placed.cells.front().x, placed.cells.front().y});
		return field.BreaksNothing(before);
	});
}

bool FBattlefield::SetFoundationElevation(int32 id, float elevation)
{
	if (!mState->foundations.contains(id) || !std::isfinite(elevation))
	{
		return false;
	}
	const std::vector<FTerrainIssue> before = CurrentIssues();
	return Transact([&](FBattlefield& field)
	{
		FFoundation& foundation = field.mState->foundations.at(id);
		const FState::FLayer& layer = field.mState->layers[foundation.layer];
		if (foundation.terrain != EFoundationTerrain::Keep)
		{
			elevation = layer.baseHeight +
				StepsFor(layer.heights, layer.baseHeight, elevation) * layer.heights.GetStepSize();
		}
		const float moved = elevation - foundation.elevation;
		foundation.elevation = elevation;
		// Whatever stands on the storeys above goes up or down with them.
		if (const auto built = field.mState->buildings.find(id); built != field.mState->buildings.end())
		{
			for (const int32 storey : built->second.layers)
			{
				field.mState->layers[storey].baseHeight += moved;
			}
		}
		if (foundation.terrain != EFoundationTerrain::Keep)
		{
			// From the old ground, not from what the last height left behind.
			field.RestoreGround(foundation);
			field.LevelGround(foundation);
		}
		field.Publish(EBattlefieldChange::Structure, static_cast<uint32>(id),
		              {foundation.layer, foundation.cells.front().x, foundation.cells.front().y});
		return field.BreaksNothing(before);
	});
}

bool FBattlefield::RemoveFoundation(int32 id)
{
	if (mState->buildings.contains(id) || !mState->foundations.contains(id))
	{
		return false;
	}
	const std::vector<FTerrainIssue> before = CurrentIssues();
	return Transact([&](FBattlefield& field)
	{
		const FFoundation removed = field.mState->foundations.at(id);
		field.mState->foundations.erase(id);
		field.RestoreGround(removed);
		field.Publish(EBattlefieldChange::Structure, static_cast<uint32>(id), {});
		return field.BreaksNothing(before);
	});
}

const FFoundation* FBattlefield::GetFoundation(int32 id) const
{
	const auto found = mState->foundations.find(id);
	return found == mState->foundations.end() ? nullptr : &found->second;
}

bool FBattlefield::IsInUse(const FSpot& spot) const
{
	return GetUnitAt(spot) != 0 || GetReservation(spot) != 0 || !GetObjectsAt(spot).empty();
}

bool FBattlefield::IsFounded(const FSpot& spot) const
{
	return std::ranges::any_of(mState->foundations, [&](const auto& entry)
	{
		const FFoundation& foundation = entry.second;
		return foundation.layer == spot.layer &&
			std::ranges::find(foundation.cells, spot.Coord()) != foundation.cells.end();
	});
}

bool FBattlefield::GetFoundationInfo(int32 id, FFoundationInfo& out) const
{
	const FFoundation* foundation = GetFoundation(id);
	if (foundation == nullptr)
	{
		return false;
	}
	const FState::FLayer& layer = mState->layers[foundation->layer];
	out = {foundation->elevation, 1.0e30f, -1.0e30f};
	for (const FCoord& corner : layer.heights.CornersOf(foundation->cells))
	{
		const float ground =
			layer.baseHeight + layer.heights.GetCorner(corner.x, corner.y) * layer.heights.GetStepSize();
		out.lowestGround = std::min(out.lowestGround, ground);
		out.highestGround = std::max(out.highestGround, ground);
	}
	return true;
}

float FBattlefield::SuggestFoundationElevation(int32 layer, const std::vector<FCoord>& cells,
                                               EFoundationFit fit) const
{
	if (layer < 0 || layer >= GetLayerCount())
	{
		return 0.0f;
	}
	const FState::FLayer& ground = mState->layers[layer];
	const std::vector<FCoord> corners = ground.heights.CornersOf(cells);
	if (corners.empty())
	{
		return 0.0f;
	}
	int32 low = 32767;
	int32 high = -32768;
	double sum = 0.0;
	for (const FCoord& corner : corners)
	{
		const int32 steps = ground.heights.GetCorner(corner.x, corner.y);
		low = std::min(low, steps);
		high = std::max(high, steps);
		sum += steps;
	}
	const double chosen = fit == EFoundationFit::Lowest
		                      ? low
		                      : fit == EFoundationFit::Highest ? high : std::round(sum / corners.size());
	return ground.baseHeight + static_cast<float>(chosen) * ground.heights.GetStepSize();
}

ERampResult FBattlefield::CheckRamp(const FRamp& ramp, FRampInfo* info) const
{
	if (ramp.id <= 0 || !(ramp.cost > 0.0f) || !std::isfinite(ramp.cost) ||
		!(ramp.maxSlope > 0.0f && ramp.maxSlope < 90.0f) ||
		(ramp.kind == ERampKind::Stairs && !(ramp.maxStepHeight > 0.0f)))
	{
		return ERampResult::BadRecord;
	}
	if (!HasSurface(ramp.from) || !HasSurface(ramp.to) || ramp.from == ramp.to)
	{
		return ERampResult::NoFloor;
	}
	FRampInfo found;
	found.rise = std::fabs(GetElevation(ramp.to) - GetElevation(ramp.from));
	found.run = static_cast<float>(std::hypot(ramp.to.x - ramp.from.x, ramp.to.y - ramp.from.y));
	found.slope = static_cast<float>(std::atan2(found.rise, found.run) * kDegrees);
	if (ramp.kind == ERampKind::Stairs)
	{
		const float steps = std::ceil(found.rise / ramp.maxStepHeight - 1.0e-4f);
		found.steps = static_cast<int32>(std::min(steps, 1.0e6f));
	}
	if (info)
	{
		*info = found;
	}
	if (found.rise <= 0.0f)
	{
		return ERampResult::NoRise;
	}
	return found.slope > ramp.maxSlope + 1.0e-3f ? ERampResult::TooSteep : ERampResult::Ok;
}

bool FBattlefield::AddRamp(const FRamp& ramp)
{
	if (mState->ramps.contains(ramp.id) || CheckRamp(ramp) != ERampResult::Ok)
	{
		return false;
	}
	// A link already there belongs to someone else.
	const bool linked = std::ranges::any_of(GetLinks(), [&](const FLayerLink& link)
	{
		return (link.from == ramp.from && link.to == ramp.to) || (link.from == ramp.to && link.to == ramp.from);
	});
	if (linked || !AddLink({ramp.from, ramp.to, ramp.cost, false}))
	{
		return false;
	}
	mState->ramps.emplace(ramp.id, ramp);
	Publish(EBattlefieldChange::Structure, static_cast<uint32>(ramp.id), ramp.from);
	return true;
}

bool FBattlefield::RemoveRamp(int32 id)
{
	const auto found = mState->ramps.find(id);
	if (found == mState->ramps.end())
	{
		return false;
	}
	const FRamp ramp = found->second;
	mState->ramps.erase(found);
	RemoveLink(ramp.from, ramp.to);
	Publish(EBattlefieldChange::Structure, static_cast<uint32>(id), ramp.from);
	return true;
}

EBuildingResult FBattlefield::CheckBuilding(const FBuilding& building) const
{
	if (building.id <= 0 || mState->foundations.contains(building.id) || building.cells.empty() ||
		building.floors < 1 || building.floors > kMaxFloors || !(building.floorHeight > 0.0f) ||
		!std::isfinite(building.floorHeight) || !(building.maxGroundDifference >= 0.0f))
	{
		return EBuildingResult::BadRecord;
	}
	for (const FCoord& cell : building.cells)
	{
		if (!IsOpenGround({0, cell.x, cell.y}))
		{
			return EBuildingResult::NoFloor;
		}
		if (IsFounded({0, cell.x, cell.y}) || IsInUse({0, cell.x, cell.y}))
		{
			return EBuildingResult::Taken;
		}
	}
	const float rough = SuggestFoundationElevation(0, building.cells, EFoundationFit::Highest) -
		SuggestFoundationElevation(0, building.cells, EFoundationFit::Lowest);
	return rough > building.maxGroundDifference ? EBuildingResult::TooUneven : EBuildingResult::Ok;
}

bool FBattlefield::AddBuilding(const FBuilding& building)
{
	if (CheckBuilding(building) != EBuildingResult::Ok)
	{
		return false;
	}
	return Transact([&](FBattlefield& field)
	{
		FFoundation foundation;
		foundation.id = building.id;
		foundation.cells = building.cells;
		foundation.elevation = field.SuggestFoundationElevation(0, building.cells, EFoundationFit::Highest);
		if (!field.AddFoundation(foundation))
		{
			return false;
		}
		const float ground = field.GetFoundation(building.id)->elevation; // as stored: rounded to a step
		FState::FBuilt built{building, {}};
		for (int32 floor = 1; floor < building.floors; ++floor)
		{
			FLayerConfig storey;
			storey.name = "building " + std::to_string(building.id) + " floor " + std::to_string(floor);
			storey.baseHeight = ground + building.floorHeight * static_cast<float>(floor);
			storey.surface = building.cells;
			const int32 layer = field.AddLayer(storey);
			if (layer < 0)
			{
				return false;
			}
			built.layers.push_back(layer);
		}
		field.mState->buildings.emplace(building.id, std::move(built));
		return true;
	});
}

int32 FBattlefield::GetBuildingLayer(int32 id, int32 floor) const
{
	const auto found = mState->buildings.find(id);
	if (found == mState->buildings.end() || floor < 0 || floor >= found->second.record.floors)
	{
		return -1;
	}
	return floor == 0 ? 0 : found->second.layers[floor - 1];
}

std::vector<FSpot> FBattlefield::GetRoom(const FSpot& spot) const
{
	std::vector<FSpot> room;
	if (!HasSurface(spot))
	{
		return room;
	}
	std::set<uint64> seen{SearchKey(spot)};
	room.push_back(spot);
	for (size_t i = 0; i < room.size(); ++i)
	{
		const FSpot at = room[i];
		for (int32 side = 0; side < 4; ++side)
		{
			constexpr int32 kX[] = {1, 0, -1, 0};
			constexpr int32 kY[] = {0, 1, 0, -1};
			const FSpot next{at.layer, at.x + kX[side], at.y + kY[side]};
			if (HasSurface(next) && GetEdge(at, static_cast<EDirection>(side)) == EEdgeKind::Open &&
				seen.insert(SearchKey(next)).second)
			{
				room.push_back(next);
			}
		}
	}
	return room;
}
