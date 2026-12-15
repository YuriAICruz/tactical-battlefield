// FGridMath grid <-> world conversions beyond the 100-unit, no-offset cases.
#include "Tests/GridTestsHelper.h"
#include "Math/GridMath.h"

namespace
{
const FUintVector kNoOffset(0, 0, 0);
}

GRID_TEST(Math, OtherTileSize)
{
	TestTrue(TEXT("GridToWorld with 32"), FGridMath::GridToWorld(3, 2, 32.f, kNoOffset) == FVector(96, 64, 0));
	TestTrue(TEXT("Back to (3,2)"), FGridMath::WorldToGrid(FVector(96, 64, 0), 32.f, kNoOffset) == Coord{3, 2});
	TestTrue(TEXT("Just before the edge floors down"),
	         FGridMath::WorldToGrid(FVector(95.9, 63.9, 0), 32.f, kNoOffset) == Coord{2, 1});
	return true;
}

GRID_TEST(Math, FractionalTileSize)
{
	TestTrue(TEXT("GridToWorld with 0.5"), FGridMath::GridToWorld(4, 6, 0.5f, kNoOffset) == FVector(2, 3, 0));
	TestTrue(TEXT("Back to (4,6)"), FGridMath::WorldToGrid(FVector(2.2, 3.4, 0), 0.5f, kNoOffset) == Coord{4, 6});
	return true;
}

GRID_TEST(Math, NegativeCoordinates)
{
	TestTrue(TEXT("GridToWorld(-2,-1)"), FGridMath::GridToWorld(-2, -1, 100.f, kNoOffset) == FVector(-200, -100, 0));
	TestTrue(TEXT("WorldToGrid floors toward -inf"),
	         FGridMath::WorldToGrid(FVector(-0.5, -150, 0), 100.f, kNoOffset) == Coord{-1, -2});
	return true;
}

GRID_TEST(Math, CenteredRoundTripWithOffset)
{
	const FUintVector offset(100, 40, 0);
	bool allMatch = true;
	for (int32 y = 0; y < 4; ++y)
	{
		for (int32 x = 0; x < 6; ++x)
		{
			const FVector world = FGridMath::GridToWorldCentered(x, y, 50.f, 6, 4, offset);
			const FVector inside = world + FVector(25, 25, 0);
			allMatch = allMatch && FGridMath::WorldCenteredToGrid(world, 50.f, 6, 4, offset) == Coord{x, y} &&
				FGridMath::WorldCenteredToGrid(inside, 50.f, 6, 4, offset) == Coord{x, y};
		}
	}
	TestTrue(TEXT("Every tile (corner and middle) round trips"), allMatch);
	return true;
}

GRID_TEST(Math, CoordOverloadsMatch)
{
	const FUintVector offset(10, 20, 0);
	TestTrue(TEXT("GridToWorld"),
	         FGridMath::GridToWorld(Coord{3, 4}, 100.f, offset) == FGridMath::GridToWorld(3, 4, 100.f, offset));
	TestTrue(TEXT("GridToWorldCentered"),
	         FGridMath::GridToWorldCentered(Coord{3, 4}, 100.f, 8, 8, offset) ==
	         FGridMath::GridToWorldCentered(3, 4, 100.f, 8, 8, offset));
	return true;
}
