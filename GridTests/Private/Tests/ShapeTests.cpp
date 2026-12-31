// Distances and area shapes of FGridShapes.
#include "GridTestsHelper.h"
#include "Math/GridShapes.h"

GRID_TEST(Shapes, B35_DistanceMetrics)
{
	TestEqual(TEXT("Manhattan"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Manhattan), 7.0);
	TestEqual(TEXT("Chebyshev"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Chebyshev), 4.0);
	TestEqual(TEXT("Euclidean"), FGridShapes::Distance({0, 0}, {3, 4}, EDistanceMetric::Euclidean), 5.0);
	return true;
}

GRID_TEST(Shapes, B37_AreaShapes)
{
	const FGrid grid(11, 11);
	std::vector<Coord> out;
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Manhattan, out);
	TestEqual(TEXT("Diamond"), out.size(), size_t{13});
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Chebyshev, out);
	TestEqual(TEXT("Square"), out.size(), size_t{25});
	FGridShapes::Radius(grid, {5, 5}, 2, EDistanceMetric::Euclidean, out);
	TestEqual(TEXT("Disc"), out.size(), size_t{13});
	FGridShapes::Radius(grid, {0, 0}, 2000000000, EDistanceMetric::Manhattan, out);
	TestEqual(TEXT("Huge radius is the grid"), out.size(), size_t{121});
	FGridShapes::Line(grid, {0, 0}, {4, 2}, out);
	TestEqual(TEXT("Line cells"), out.size(), size_t{5});
	TestTrue(TEXT("Line ends"), out.front() == Coord{0, 0} && out.back() == Coord{4, 2});
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 45.0, out);
	TestEqual(TEXT("Cone"), out.size(), size_t{4});
	FGridShapes::Cone(grid, {5, 5}, {0, 0}, 2, 45.0, out);
	TestTrue(TEXT("No direction"), out.empty());
	return true;
}

GRID_TEST(Shapes, B37_ConeExtremesAndFarLine)
{
	const FGrid grid(11, 11);
	std::vector<Coord> out;
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 180.0, out);
	TestEqual(TEXT("Half angle 180 is the disc without the origin"), out.size(), size_t{12});
	FGridShapes::Cone(grid, {5, 5}, {1, 0}, 2, 0.0, out);
	TestEqual(TEXT("Zero angle is a ray"), out.size(), size_t{2});
	FGridShapes::Line(grid, {0, 0}, {1000000, 0}, out);
	TestTrue(TEXT("Too far apart is empty"), out.empty());
	return true;
}
