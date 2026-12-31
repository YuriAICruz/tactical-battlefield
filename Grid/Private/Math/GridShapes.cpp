#include "Math/GridShapes.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
	// Calls fn for every grid tile inside the box of side 2*extent+1 around center.
	template <class TFn>
	void ForBox(const FGrid& grid, const FGrid::FGridCoordinate& center, int32 extent, TFn&& fn)
	{
		const int64 minX = std::max<int64>(0, static_cast<int64>(center.x) - extent);
		const int64 minY = std::max<int64>(0, static_cast<int64>(center.y) - extent);
		const int64 maxX = std::min<int64>(grid.GetWidth() - 1, static_cast<int64>(center.x) + extent);
		const int64 maxY = std::min<int64>(grid.GetHeight() - 1, static_cast<int64>(center.y) + extent);
		for (int64 y = minY; y <= maxY; ++y)
		{
			for (int64 x = minX; x <= maxX; ++x)
			{
				fn(FGrid::FGridCoordinate(static_cast<int32>(x), static_cast<int32>(y)));
			}
		}
	}
}

double FGridShapes::Distance(const FCoord& a, const FCoord& b, EDistanceMetric metric)
{
	const double dx = std::abs(static_cast<double>(a.x) - b.x);
	const double dy = std::abs(static_cast<double>(a.y) - b.y);
	switch (metric)
	{
	case EDistanceMetric::Chebyshev:
		return std::max(dx, dy);
	case EDistanceMetric::Euclidean:
		return std::sqrt(dx * dx + dy * dy);
	default:
		return dx + dy;
	}
}

EDistanceMetric FGridShapes::AdjacencyMetric(EAdjacency adjacency)
{
	return adjacency == EAdjacency::Four ? EDistanceMetric::Manhattan : EDistanceMetric::Chebyshev;
}

bool FGridShapes::AreNeighbours(const FCoord& a, const FCoord& b, EAdjacency adjacency)
{
	return Distance(a, b, AdjacencyMetric(adjacency)) == 1.0;
}

void FGridShapes::Neighbours(const FGrid& grid, const FCoord& coord, EAdjacency adjacency, std::vector<FCoord>& out)
{
	out.clear();
	if (!grid.IsValid(coord))
	{
		return;
	}
	ForBox(grid, coord, 1, [&](const FCoord& tile)
	{
		if (AreNeighbours(coord, tile, adjacency))
		{
			out.push_back(tile);
		}
	});
}

void FGridShapes::Radius(const FGrid& grid, const FCoord& center, int32 radius, EDistanceMetric metric,
                         std::vector<FCoord>& out)
{
	out.clear();
	if (radius < 0)
	{
		return;
	}
	radius = std::min(radius, kMaxExtent);
	ForBox(grid, center, radius, [&](const FCoord& tile)
	{
		if (Distance(center, tile, metric) <= radius)
		{
			out.push_back(tile);
		}
	});
}

void FGridShapes::Rect(const FGrid& grid, const FCoord& a, const FCoord& b, std::vector<FCoord>& out)
{
	out.clear();
	const int32 minX = std::max(0, std::min(a.x, b.x));
	const int32 minY = std::max(0, std::min(a.y, b.y));
	const int32 maxX = std::min(grid.GetWidth() - 1, std::max(a.x, b.x));
	const int32 maxY = std::min(grid.GetHeight() - 1, std::max(a.y, b.y));
	for (int32 y = minY; y <= maxY; ++y)
	{
		for (int32 x = minX; x <= maxX; ++x)
		{
			out.emplace_back(x, y);
		}
	}
}

void FGridShapes::Line(const FGrid& grid, const FCoord& a, const FCoord& b, std::vector<FCoord>& out)
{
	out.clear();
	// A line between two points far outside the grid would walk forever for nothing.
	if (std::abs(static_cast<int64>(a.x) - b.x) > 4 * kMaxExtent ||
		std::abs(static_cast<int64>(a.y) - b.y) > 4 * kMaxExtent)
	{
		return;
	}
	const int32 dx = std::abs(b.x - a.x);
	const int32 dy = std::abs(b.y - a.y);
	const int32 sx = a.x < b.x ? 1 : -1;
	const int32 sy = a.y < b.y ? 1 : -1;
	int32 err = dx - dy;
	FCoord at = a;
	while (true)
	{
		if (grid.IsValid(at))
		{
			out.push_back(at);
		}
		if (at == b)
		{
			return;
		}
		const int32 e2 = err * 2;
		if (e2 > -dy)
		{
			err -= dy;
			at.x += sx;
		}
		if (e2 < dx)
		{
			err += dx;
			at.y += sy;
		}
	}
}

void FGridShapes::Cone(const FGrid& grid, const FCoord& origin, const FCoord& direction, int32 range,
                       double halfAngleDegrees, std::vector<FCoord>& out)
{
	out.clear();
	const double length = std::hypot(static_cast<double>(direction.x), static_cast<double>(direction.y));
	if (length == 0.0 || range <= 0 || std::isnan(halfAngleDegrees))
	{
		return;
	}
	const double cosLimit = std::cos(std::clamp(halfAngleDegrees, 0.0, 180.0) * std::numbers::pi / 180.0);
	range = std::min(range, kMaxExtent);
	ForBox(grid, origin, range, [&](const FCoord& tile)
	{
		const double distance = Distance(origin, tile, EDistanceMetric::Euclidean);
		if (distance == 0.0 || distance > range)
		{
			return;
		}
		const double dot = (static_cast<double>(tile.x) - origin.x) * direction.x +
			(static_cast<double>(tile.y) - origin.y) * direction.y;
		// The epsilon keeps tiles lying exactly on the edge of the cone.
		if (dot / (distance * length) >= cosLimit - 1e-9)
		{
			out.push_back(tile);
		}
	});
}
