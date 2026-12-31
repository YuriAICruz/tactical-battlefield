// FHeightMap (docs/features/37, phase 3).
#include "Tests/GridTestsHelper.h"
#include "Core/HeightMap.h"

namespace
{
	// 4x4 cells, half a unit per step, cell (1,1) flat at 4 steps (2.0).
	FHeightMap Peak()
	{
		FHeightMap map(4, 4, 0.5f);
		map.SetCellSteps(1, 1, 4);
		return map;
	}
}

GRID_TEST(Height, G01_PerCellHeights)
{
	const FHeightMap map = Peak();
	TestEqual(TEXT("Set cell"), map.GetCellHeight(1, 1), 2.0f);
	TestEqual(TEXT("Side neighbour slopes"), map.GetCellHeight(0, 1), 1.0f);
	TestEqual(TEXT("Corner neighbour"), map.GetCellHeight(0, 0), 0.5f);
	TestEqual(TEXT("Far cell untouched"), map.GetCellHeight(3, 3), 0.0f);
	TestEqual(TEXT("Outside"), map.GetCellHeight(9, 9), 0.0f);
	return true;
}

GRID_TEST(Height, G02_Resolution)
{
	FHeightMap map(2, 2, 0.25f);
	map.SetCellSteps(0, 0, 3);
	TestEqual(TEXT("Fractional"), map.GetCellHeight(0, 0), 0.75f);
	TestTrue(TEXT("Coarser step"), map.SetStepSize(1.0f));
	TestEqual(TEXT("Same steps, new unit"), map.GetCellHeight(0, 0), 3.0f);
	TestFalse(TEXT("Zero refused"), map.SetStepSize(0.0f));
	return true;
}

GRID_TEST(Height, G03_Interpolation)
{
	const FHeightMap map = Peak();
	TestEqual(TEXT("Half way up the side"), map.Sample(0.5f, 1.5f), 1.0f);
	TestEqual(TEXT("On the top"), map.Sample(1.5f, 1.5f), 2.0f);
	TestEqual(TEXT("Clamped"), map.Sample(-5.0f, -5.0f), 0.0f);
	return true;
}

GRID_TEST(Height, G04_SharedBoundaries)
{
	const FHeightMap map = Peak();
	TestTrue(TEXT("Both sides of the border agree"),
	         std::abs(map.Sample(0.999999f, 1.5f) - map.Sample(1.0f, 1.5f)) < 0.001f);
	TestEqual(TEXT("Corner value"), map.GetCorner(1, 1), 4);
	float low = 0.0f;
	float high = 0.0f;
	TestTrue(TEXT("Range"), map.GetCellRange(0, 1, low, high));
	TestEqual(TEXT("Low"), low, 0.0f);
	TestEqual(TEXT("High"), high, 2.0f);
	return true;
}

GRID_TEST(Height, G06_ElevationMap)
{
	const std::vector<float> map = Peak().ToElevationMap();
	TestEqual(TEXT("One value per cell"), map.size(), size_t{16});
	TestEqual(TEXT("Row major"), map[5], 2.0f);
	return true;
}

GRID_TEST(Height, G07_RegionChangesStayInside)
{
	FHeightMap map(5, 5);
	map.RaiseRegion({{0, 0}}, 3);
	map.RaiseRegion({{0, 0}}, 2);
	TestEqual(TEXT("Added"), map.GetCellHeight(0, 0), 5.0f);
	TestEqual(TEXT("Cells two away untouched"), map.GetCellHeight(2, 0), 0.0f);
	map.RaiseRegion({{0, 0}}, 2000000000);
	TestEqual(TEXT("Saturates"), map.GetCorner(0, 0), INT16_MAX);
	return true;
}

GRID_TEST(Height, G08_RegionSelection)
{
	const FHeightMap map(5, 5);
	TestEqual(TEXT("Two cells share two corners"), map.CornersOf({{0, 0}, {1, 0}}).size(), size_t{6});
	TestEqual(TEXT("Outside cells skipped"), map.CornersOf({{9, 9}}).size(), size_t{0});
	return true;
}

GRID_TEST(Height, G12_Slopes)
{
	const FHeightMap map = Peak();
	TestTrue(TEXT("Uphill"), std::abs(map.GetSlopeBetween({0, 1}, {1, 1}) - 45.0f) < 0.01f);
	TestTrue(TEXT("Downhill"), std::abs(map.GetSlopeBetween({1, 1}, {0, 1}) + 45.0f) < 0.01f);
	TestEqual(TEXT("Same cell"), map.GetSlopeBetween({1, 1}, {1, 1}), 0.0f);
	TestEqual(TEXT("Flat top"), map.GetCellSlope(1, 1), 0.0f);
	return true;
}

GRID_TEST(Height, G13_GradientAndSteepCells)
{
	const FHeightMap map = Peak();
	const FVector gradient = map.GetGradient(0, 1);
	TestEqual(TEXT("Rises along x"), gradient.X, 2.0);
	TestEqual(TEXT("Level along y"), gradient.Y, 0.0);
	TestEqual(TEXT("The eight cells around the peak are abrupt"), map.FindSteepCells(60.0f).size(), size_t{8});
	return true;
}

GRID_TEST(Height, G14_WorldCoordinates)
{
	const FVector world = Peak().CellToWorld({1, 1}, 2.0f);
	TestTrue(TEXT("Centre with height"), world == FVector(3.0, 3.0, 2.0));
	return true;
}

GRID_TEST(Height, G15_CellsByElevation)
{
	TestTrue(TEXT("Only the top"), Peak().FindCellsBetween(1.5f, 2.5f) == std::vector<Coord>{{1, 1}});
	return true;
}

GRID_TEST(Height, G30_StitchSections)
{
	FHeightMap west(2, 2);
	FHeightMap east(2, 2);
	west.SetCorner(2, 1, 3);
	TestTrue(TEXT("East"), west.StitchEast(east));
	TestEqual(TEXT("Shared corner copied"), east.GetCorner(0, 1), 3);
	FHeightMap south(2, 2);
	west.SetCorner(1, 2, 7);
	TestTrue(TEXT("South"), west.StitchSouth(south));
	TestEqual(TEXT("Copied down"), south.GetCorner(1, 0), 7);
	FHeightMap wrong(3, 3);
	TestFalse(TEXT("Other length"), west.StitchEast(wrong));
	TestFalse(TEXT("Corners need the exact count"), west.SetCorners({1, 2, 3}));
	return true;
}
