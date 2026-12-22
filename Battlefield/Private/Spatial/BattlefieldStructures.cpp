// Objects on uneven ground and walls of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace
{
	constexpr float kFlatClearance = 0.1f; // a flat area has nothing solid this low over its ground

	// The two grid corners of a cell side.
	std::array<FGrid::FGridCoordinate, 2> CornersOfSide(const FSpot& spot, EDirection side)
	{
		const int32 x = spot.x;
		const int32 y = spot.y;
		switch (side)
		{
		case EDirection::East:
			return {{{x + 1, y}, {x + 1, y + 1}}};
		case EDirection::South:
			return {{{x, y + 1}, {x + 1, y + 1}}};
		case EDirection::West:
			return {{{x, y}, {x, y + 1}}};
		default:
			return {{{x, y}, {x + 1, y}}};
		}
	}

	FSpot Across(const FSpot& spot, EDirection side)
	{
		constexpr int32 kX[] = {1, 0, -1, 0};
		constexpr int32 kY[] = {0, 1, 0, -1};
		const int32 i = static_cast<int32>(side) & 3;
		return {spot.layer, spot.x + kX[i], spot.y + kY[i]};
	}
}

bool FBattlefield::GetObjectPose(int32 id, FObjectPose& out) const
{
	const FEnvironmentObject* object = GetObject(id);
	if (object == nullptr)
	{
		return false;
	}
	const std::vector<FSpot> cells = CellsOf(*object);
	const FState::FLayer& layer = mState->layers[object->origin.layer];
	float sum = 0.0f;
	float highest = -1.0e30f;
	FVector gradient{0.0, 0.0, 0.0};
	for (const FSpot& cell : cells)
	{
		sum += GetElevation(cell);
		float low = 0.0f;
		float high = 0.0f;
		layer.heights.GetCellRange(cell.x, cell.y, low, high);
		highest = std::max(highest, layer.baseHeight + high);
		const FVector slope = layer.heights.GetGradient(cell.x, cell.y);
		gradient.X += slope.X / static_cast<double>(cells.size());
		gradient.Y += slope.Y / static_cast<double>(cells.size());
	}
	out = {};
	if (object->alignToSurface)
	{
		out.elevation = sum / static_cast<float>(cells.size()) + object->zOffset;
		const double length = std::sqrt(gradient.X * gradient.X + gradient.Y * gradient.Y + 1.0);
		out.normal = {-gradient.X / length, -gradient.Y / length, 1.0 / length};
	}
	else
	{
		// Upright things rest on the highest ground under them, so nothing is buried.
		out.elevation = highest + object->zOffset;
	}
	return true;
}

std::vector<FSpot> FBattlefield::FindFlatAreas(int32 layer, int32 width, int32 height, float tolerance) const
{
	std::vector<FSpot> origins;
	if (layer < 0 || layer >= GetLayerCount() || width < 1 || height < 1 || width > GetWidth() ||
		height > GetHeight() || !(tolerance >= 0.0f))
	{
		return origins;
	}
	const FHeightMap& heights = mState->layers[layer].heights;
	// Each cell is looked at once; its range is then combined along rows and after that down columns. A cell that
	// cannot be used gets an endless range, which no tolerance accepts.
	struct FRange
	{
		float low = 1.0e30f;
		float high = -1.0e30f;
		bool open = true;

		void Add(const FRange& other)
		{
			low = std::min(low, other.low);
			high = std::max(high, other.high);
			open = open && other.open;
		}
	};
	const int32 columns = GetWidth() - width + 1;
	std::vector<FRange> rows(static_cast<size_t>(columns) * GetHeight());
	std::vector<FRange> line(GetWidth());
	for (int32 y = 0; y < GetHeight(); ++y)
	{
		for (int32 x = 0; x < GetWidth(); ++x)
		{
			const FSpot cell{layer, x, y};
			FRange& range = line[x] = {};
			range.open = IsOpenGround(cell) && GetUnitAt(cell) == 0 && GetReservation(cell) == 0 &&
				!Collides(cell, 0.0f, kFlatClearance) && heights.GetCellRange(x, y, range.low, range.high);
		}
		for (int32 x = 0; x < columns; ++x)
		{
			FRange& row = rows[static_cast<size_t>(y) * columns + x];
			for (int32 i = 0; i < width; ++i)
			{
				row.Add(line[x + i]);
			}
		}
	}
	for (int32 y = 0; y + height <= GetHeight(); ++y)
	{
		for (int32 x = 0; x < columns; ++x)
		{
			FRange area;
			for (int32 i = 0; i < height; ++i)
			{
				area.Add(rows[static_cast<size_t>(y + i) * columns + x]);
			}
			if (area.open && area.high - area.low <= tolerance)
			{
				origins.push_back({layer, x, y});
			}
		}
	}
	return origins;
}

std::vector<FTerrainIssue> FBattlefield::CheckTerrain(int32 layer, const FHeightMap& heights) const
{
	std::vector<FTerrainIssue> issues;
	if (layer < 0 || layer >= GetLayerCount() || heights.GetWidth() != GetWidth() ||
		heights.GetHeight() != GetHeight())
	{
		return issues;
	}
	const std::vector<FTerrainIssue> built = CheckStructures(layer, heights);
	issues.insert(issues.end(), built.begin(), built.end());
	for (const auto& [id, object] : mState->objects)
	{
		if (object.origin.layer == layer && std::ranges::any_of(CellsOf(object), [&](const FSpot& cell)
		{
			return FState::IsTooSteep(heights, cell, object.maxSlope);
		}))
		{
			issues.push_back({ETerrainIssue::ObjectTooSteep, id});
		}
	}
	return issues;
}

bool FBattlefield::AddWall(const FWallRun& wall)
{
	if (wall.id <= 0 || mState->walls.contains(wall.id) || wall.segments.empty() || !(wall.height > 0.0f) ||
		!std::isfinite(wall.height))
	{
		return false;
	}
	std::set<uint64> taken;
	std::set<std::pair<int32, int32>> corners;
	for (const FWallSegmentRef& segment : wall.segments)
	{
		if (!IsValid(segment.spot) || segment.spot.layer != wall.segments.front().spot.layer ||
			GetEdge(segment.spot, segment.side) != EEdgeKind::Open ||
			!taken.insert(EdgeKey(segment.spot, segment.side)).second)
		{
			return false;
		}
		const uint32 unit = GetUnitAt(segment.spot);
		const FSpot other = Across(segment.spot, segment.side);
		if (unit != 0 && IsValid(other) && GetUnitAt(other) == unit)
		{
			return false;
		}
		const auto ends = CornersOfSide(segment.spot, segment.side);
		if (!corners.empty() && !corners.contains({ends[0].x, ends[0].y}) && !corners.contains({ends[1].x, ends[1].y}))
		{
			return false;
		}
		corners.insert({ends[0].x, ends[0].y});
		corners.insert({ends[1].x, ends[1].y});
	}
	mState->walls.emplace(wall.id, wall);
	for (const FWallSegmentRef& segment : wall.segments)
	{
		SetEdge(segment.spot, segment.side, EEdgeKind::Wall); // cannot fail: the spot is valid
		mState->wallSides[EdgeKey(segment.spot, segment.side)] = wall.id;
	}
	Publish(EBattlefieldChange::Structure, static_cast<uint32>(wall.id), wall.segments.front().spot);
	return true;
}

bool FBattlefield::RemoveWall(int32 id)
{
	const auto found = mState->walls.find(id);
	if (found == mState->walls.end())
	{
		return false;
	}
	const std::vector<FWallSegmentRef> segments = found->second.segments;
	mState->walls.erase(found);
	for (const FWallSegmentRef& segment : segments)
	{
		mState->wallSides.erase(EdgeKey(segment.spot, segment.side)); // first, so that the side may be opened
		SetEdge(segment.spot, segment.side, EEdgeKind::Open);
	}
	Publish(EBattlefieldChange::Structure, static_cast<uint32>(id), segments.front().spot);
	return true;
}

const FWallRun* FBattlefield::GetWall(int32 id) const
{
	const auto found = mState->walls.find(id);
	return found == mState->walls.end() ? nullptr : &found->second;
}

std::vector<FWallPiece> FBattlefield::GetWallGeometry(int32 id) const
{
	std::vector<FWallPiece> pieces;
	const FWallRun* wall = GetWall(id);
	if (wall == nullptr)
	{
		return pieces;
	}
	const FState::FLayer& layer = mState->layers[wall->segments.front().spot.layer];
	const auto ground = [&layer](const FGrid::FGridCoordinate& corner)
	{
		return layer.baseHeight + layer.heights.GetCorner(corner.x, corner.y) * layer.heights.GetStepSize();
	};
	float highest = -1.0e30f;
	for (const FWallSegmentRef& segment : wall->segments)
	{
		const auto ends = CornersOfSide(segment.spot, segment.side);
		const float from = ground(ends[0]);
		const float to = ground(ends[1]);
		highest = std::max({highest, from, to});
		pieces.push_back({ends[0], ends[1], from, to, from + wall->height, to + wall->height});
	}
	for (FWallPiece& piece : pieces)
	{
		if (wall->top == EWallTop::Level)
		{
			piece.topFrom = piece.topTo = highest + wall->height;
		}
		else if (wall->top == EWallTop::Stepped)
		{
			piece.topFrom = piece.topTo = std::max(piece.baseFrom, piece.baseTo) + wall->height;
			piece.baseFrom = piece.baseTo = std::min(piece.baseFrom, piece.baseTo);
		}
	}
	return pieces;
}
