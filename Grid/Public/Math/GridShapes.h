#pragma once
#include "Core/Grid.h"
#include <vector>

enum class EDistanceMetric : uint8
{
	Manhattan,
	Chebyshev,
	Euclidean
};

enum class EAdjacency : uint8
{
	Four,
	Eight
};

// Geometry on tile coordinates. Every function that returns tiles only returns tiles inside the grid, without
// duplicates, and clears `out` first. Nothing here looks at weights, sight flags or units.
class GRID_API FGridShapes
{
public:
	using FCoord = FGrid::FGridCoordinate;

	// Largest radius, length or range the shape functions accept; bigger values are clamped to it.
	static constexpr int32 kMaxExtent = 0xFFFF;

	static double Distance(const FCoord& a, const FCoord& b, EDistanceMetric metric);
	// The metric under which neighbours are at distance 1.
	static EDistanceMetric AdjacencyMetric(EAdjacency adjacency);
	static bool AreNeighbours(const FCoord& a, const FCoord& b, EAdjacency adjacency);
	static void Neighbours(const FGrid& grid, const FCoord& coord, EAdjacency adjacency, std::vector<FCoord>& out);
	// Tiles within `radius` of `center` under the metric: Manhattan gives a diamond, Chebyshev a square,
	// Euclidean a disc. The centre is included.
	static void Radius(const FGrid& grid, const FCoord& center, int32 radius, EDistanceMetric metric,
	                   std::vector<FCoord>& out);
	// Rectangle with both corners included, in any corner order.
	static void Rect(const FGrid& grid, const FCoord& a, const FCoord& b, std::vector<FCoord>& out);
	// Bresenham line from a to b, ends included, in order from a. Empty when the ends are more than 4 * kMaxExtent
	// apart on an axis.
	static void Line(const FGrid& grid, const FCoord& a, const FCoord& b, std::vector<FCoord>& out);
	// Tiles within `range` (Euclidean) of `origin` whose direction differs from `direction` by at most
	// `halfAngleDegrees`. The origin is not included. Empty for a zero direction.
	static void Cone(const FGrid& grid, const FCoord& origin, const FCoord& direction, int32 range,
	                 double halfAngleDegrees, std::vector<FCoord>& out);
};
