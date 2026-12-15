#include "Framework/AutomationShim.h"
#include "Math/GridMath.h"
#include "Core/Grid.h"
#include "Core/BaseUnit.h"
#include "Tests/TestsHelper.h"

static constexpr float kTileSize = 100.f;
const FUintVector kNoOffset(0, 0, 0);

constexpr int32 kManhattanDistance = 10;

#define GRID_TEST(ClassName) IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
ClassName, \
"Hellmarch.Battlefield.Grid." #ClassName, \
EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter )

GRID_TEST(CreationTest)

bool CreationTest::RunTest(const FString& Parameters)
{
	const FGrid Grid = TestsHelper::CreateTestGrid();
	TestEqual(TEXT("Grid width should be 10"), Grid.GetWidth(), 10);
	TestEqual(TEXT("Grid height should be 10"), Grid.GetHeight(), 10);
	return true;
}

GRID_TEST(BoundsTest)

bool BoundsTest::RunTest(const FString& Parameters)
{
	const FGrid Grid = TestsHelper::CreateTestGrid();

	TestTrue(TEXT("Valid inside grid"), Grid.IsValid(5, 5));
	TestTrue(TEXT("Origin valid"), Grid.IsValid(0, 0));

	TestFalse(TEXT("Negative X invalid"), Grid.IsValid(-1, 5));
	TestFalse(TEXT("Negative Y invalid"), Grid.IsValid(5, -1));
	TestFalse(TEXT("Out of bounds X"), Grid.IsValid(100, 5));
	TestFalse(TEXT("Out of bounds Y"), Grid.IsValid(5, 100));

	return true;
}

GRID_TEST(TileAccessTest)

bool TileAccessTest::RunTest(const FString& Parameters)
{
	const FGrid Grid = TestsHelper::CreateTestGrid();

	const FGrid::FTileData* Tile = Grid.TryGetTile(3, 3);

	TestNotNull(TEXT("Tile should exist"), Tile);

	if (!Tile)
	{
		return false;
	}

	TestEqual(TEXT("Tile X should match"), Tile->coord.x, 3);
	TestEqual(TEXT("Tile Y should match"), Tile->coord.y, 3);

	TestNull(TEXT("Invalid tile should return null"), Grid.TryGetTile(-1, -1));

	return true;
}

GRID_TEST(OccupancyTest)

bool OccupancyTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	const FGrid::FTileData* tile = Grid.TryGetTile(2, 2);
	TestNotNull(TEXT("Tile should exist"), tile);

	if (!tile)
	{
		return false;
	}

	TestNull(TEXT("Tile should start empty"), tile->unit);

	FGridEntity dummyOccupant;
	Grid.MoveUnitToTile(tile->coord, &dummyOccupant);
	// Get again to make sure it is still the same pointer.
	tile = Grid.TryGetTile(2, 2);

	TestNotNull(TEXT("Tile should now be occupied"), tile->unit);
	TestEqual(TEXT("Occupant pointer should match"), *tile->unit, dummyOccupant);

	return true;
}

GRID_TEST(ConversionBasicTest)

bool ConversionBasicTest::RunTest(const FString& Parameters)
{
	FGrid::FGridCoordinate coord(2, 3);

	FVector worldPosition = FGridMath::GridToWorld(coord, kTileSize, kNoOffset);

	TestTrue(TEXT("World X"), FMath::IsNearlyEqual(worldPosition.X, coord.x * kTileSize));
	TestTrue(TEXT("World Y"), FMath::IsNearlyEqual(worldPosition.Y, coord.y * kTileSize));

	FGrid::FGridCoordinate coordinate = FGridMath::WorldToGrid(worldPosition, kTileSize, kNoOffset);

	TestEqual(TEXT("Back X"), coordinate.x, coord.x);
	TestEqual(TEXT("Back Y"), coordinate.y, coord.y);

	return true;
}

GRID_TEST(GridToWorldOriginTest)

bool GridToWorldOriginTest::RunTest(const FString& Parameters)
{
	FVector Position =
		FGridMath::GridToWorld(
			0,
			0,
			kTileSize,
			kNoOffset);

	TestEqual(TEXT("X"), Position.X, 0.0);
	TestEqual(TEXT("Y"), Position.Y, 0.0);

	return true;
}

GRID_TEST(GridToWorldCoordinateTest)

bool GridToWorldCoordinateTest::RunTest(const FString& Parameters)
{
	FVector Position =
		FGridMath::GridToWorld(
			2,
			3,
			kTileSize,
			kNoOffset);

	TestEqual(TEXT("X"), Position.X, 200.0);
	TestEqual(TEXT("Y"), Position.Y, 300.0);

	return true;
}

GRID_TEST(GridToWorldWithOffsetTest)

bool GridToWorldWithOffsetTest::RunTest(const FString& Parameters)
{
	FVector Position =
		FGridMath::GridToWorld(
			2,
			3,
			100.f,
			FUintVector(50, 75, 0));

	TestEqual(TEXT("X"), Position.X, 250.0);
	TestEqual(TEXT("Y"), Position.Y, 375.0);

	return true;
}

GRID_TEST(WorldToGridOriginTest)

bool WorldToGridOriginTest::RunTest(const FString& Parameters)
{
	auto Coord =
		FGridMath::WorldToGrid(
			FVector(0.f, 0.f, 0.f),
			100.f,
			kNoOffset);

	TestEqual(TEXT("X"), Coord.x, 0);
	TestEqual(TEXT("Y"), Coord.y, 0);

	return true;
}

GRID_TEST(WorldToGridFlooringTest)

bool WorldToGridFlooringTest::RunTest(const FString& Parameters)
{
	auto Coord =
		FGridMath::WorldToGrid(
			FVector(299.f, 199.f, 0.f),
			100.f,
			kNoOffset);

	TestEqual(TEXT("X"), Coord.x, 2);
	TestEqual(TEXT("Y"), Coord.y, 1);

	return true;
}

GRID_TEST(WorldToGridOffsetTest)

bool WorldToGridOffsetTest::RunTest(const FString& Parameters)
{
	auto Coord =
		FGridMath::WorldToGrid(
			FVector(250.f, 375.f, 0.f),
			100.f,
			FUintVector(50, 75, 0));

	TestEqual(TEXT("X"), Coord.x, 2);
	TestEqual(TEXT("Y"), Coord.y, 3);

	return true;
}

GRID_TEST(RoundTripGridWorldGridTest)

bool RoundTripGridWorldGridTest::RunTest(const FString& Parameters)
{
	FGrid::FGridCoordinate Original(7, 4);

	FVector World =
		FGridMath::GridToWorld(
			Original,
			100.f,
			kNoOffset);

	auto Result =
		FGridMath::WorldToGrid(
			World,
			100.f,
			kNoOffset);

	TestEqual(TEXT("X"), Result.x, Original.x);
	TestEqual(TEXT("Y"), Result.y, Original.y);

	return true;
}

GRID_TEST(RoundTripGridWorldGridOffsetTest)

bool RoundTripGridWorldGridOffsetTest::RunTest(const FString& Parameters)
{
	FGrid::FGridCoordinate Original(7, 4);

	FUintVector Offset(500, 250, 0);

	FVector World =
		FGridMath::GridToWorld(
			Original,
			100.f,
			Offset);

	auto Result =
		FGridMath::WorldToGrid(
			World,
			100.f,
			Offset);

	TestEqual(TEXT("X"), Result.x, Original.x);
	TestEqual(TEXT("Y"), Result.y, Original.y);

	return true;
}

GRID_TEST(GridToWorldCenteredOriginTest)

bool GridToWorldCenteredOriginTest::RunTest(const FString& Parameters)
{
	FVector Position =
		FGridMath::GridToWorldCentered(
			0,
			0,
			100.f,
			10,
			10,
			kNoOffset);

	TestEqual(TEXT("X"), Position.X, -500.0);
	TestEqual(TEXT("Y"), Position.Y, -500.0);

	return true;
}

GRID_TEST(GridToWorldCenteredMiddleTest)

bool GridToWorldCenteredMiddleTest::RunTest(const FString& Parameters)
{
	FVector Position =
		FGridMath::GridToWorldCentered(
			5,
			5,
			100.f,
			10,
			10,
			kNoOffset);

	TestEqual(TEXT("X"), Position.X, 0.0);
	TestEqual(TEXT("Y"), Position.Y, 0.0);

	return true;
}

GRID_TEST(CenteredRoundTripTest)

bool CenteredRoundTripTest::RunTest(const FString& Parameters)
{
	FGrid::FGridCoordinate Original(3, 7);

	FVector World =
		FGridMath::GridToWorldCentered(
			Original,
			100.f,
			10,
			10,
			kNoOffset);

	auto Result =
		FGridMath::WorldCenteredToGrid(
			World,
			100.f,
			10,
			10,
			kNoOffset);

	TestEqual(TEXT("X"), Result.x, Original.x);
	TestEqual(TEXT("Y"), Result.y, Original.y);

	return true;
}

GRID_TEST(WorldToGridNegativeTest)

bool WorldToGridNegativeTest::RunTest(const FString& Parameters)
{
	auto Coord =
		FGridMath::WorldToGrid(
			FVector(-1.f, -1.f, 0.f),
			100.f,
			kNoOffset);

	TestEqual(TEXT("X"), Coord.x, -1);
	TestEqual(TEXT("Y"), Coord.y, -1);

	return true;
}

GRID_TEST(NeighbourTest)

bool NeighbourTest::RunTest(const FString& Parameters)
{
	const FGrid grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> neighbours; //TArray
	grid.GetNeighbours(FGrid::FGridCoordinate(5, 5), neighbours);

	TestEqual(TEXT("Should have 4 neighbours"), static_cast<int32>(neighbours.size()), 4);

	bool bHasUp = std::ranges::find(neighbours, FGrid::FGridCoordinate(5, 6)) != neighbours.end();
	bool bHasDown = std::ranges::find(neighbours, FGrid::FGridCoordinate(5, 4)) != neighbours.end();
	bool bHasLeft = std::ranges::find(neighbours, FGrid::FGridCoordinate(4, 5)) != neighbours.end();
	bool bHasRight = std::ranges::find(neighbours, FGrid::FGridCoordinate(6, 5)) != neighbours.end();

	TestTrue(TEXT("Has up"), bHasUp);
	TestTrue(TEXT("Has down"), bHasDown);
	TestTrue(TEXT("Has left"), bHasLeft);
	TestTrue(TEXT("Has right"), bHasRight);

	grid.GetNeighbours(FGrid::FGridCoordinate(0, 0), neighbours, 1, true);
	TestEqual(TEXT("Should have 2 neighbours and the center"), static_cast<int32>(neighbours.size()), 3);

	grid.GetNeighbours(FGrid::FGridCoordinate(5, 5), neighbours, 2, true);
	TestEqual(TEXT("Should have 12 neighbours and the center"), static_cast<int32>(neighbours.size()), 13);

	grid.GetNeighbours(FGrid::FGridCoordinate(5, 5), neighbours, 3, false);
	TestEqual(TEXT("Should have 24"), static_cast<int32>(neighbours.size()), 24);

	bHasUp = std::ranges::find(neighbours, FGrid::FGridCoordinate(5, 7)) != neighbours.end();
	bHasDown = std::ranges::find(neighbours, FGrid::FGridCoordinate(5, 2)) != neighbours.end();
	bHasLeft = std::ranges::find(neighbours, FGrid::FGridCoordinate(8, 5)) != neighbours.end();
	bHasRight = std::ranges::find(neighbours, FGrid::FGridCoordinate(6, 6)) != neighbours.end();

	TestTrue(TEXT("Has up"), bHasUp);
	TestTrue(TEXT("Has down"), bHasDown);
	TestTrue(TEXT("Has left"), bHasLeft);
	TestTrue(TEXT("Has right"), bHasRight);

	return true;
}

GRID_TEST(PathSameTileTest)

bool PathSameTileTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({5, 5}, {5, 5}, 5, Path);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path should contain one node"), static_cast<int32>(Path.size()), 1);

	if (Path.size() == 1)
	{
		TestEqual(TEXT("X"), Path[0].x, 5);
		TestEqual(TEXT("Y"), Path[0].y, 5);
	}

	return true;
}

GRID_TEST(PathHorizontalTest)

bool PathHorizontalTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({1, 1}, {4, 1}, 5, Path);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path length"), static_cast<int32>(Path.size()), 4);
	if (Path.size() == 4)
	{
		TestEqual(TEXT("Start X"), Path.front().x, 1);
		TestEqual(TEXT("End X"), Path.back().x, 4);
	}

	return true;
}

GRID_TEST(PathVerticalTest)

bool PathVerticalTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({3, 2}, {3, 6}, 6, Path);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path length"), static_cast<int32>(Path.size()), 5);
	return true;
}

GRID_TEST(PathAdjacentTest)

bool PathAdjacentTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({5, 5}, {6, 5}, 5, Path);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path should contain start and end"), static_cast<int32>(Path.size()), 2);
	return true;
}

GRID_TEST(PathInvalidStartTest)

bool PathInvalidStartTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({-1, 0}, {5, 5}, 3, Path);
	TestFalse(TEXT("Path should fail"), bFound);
	TestEqual(TEXT("Path should be empty"), static_cast<int32>(Path.size()), 0);
	return true;
}

GRID_TEST(PathInvalidEndTest)

bool PathInvalidEndTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({5, 5}, {50, 50}, 50, Path);
	TestFalse(TEXT("Path should fail"), bFound);
	return true;
}

GRID_TEST(PathBlockedDestinationTest)

bool PathBlockedDestinationTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity Occupant;
	Grid.MoveUnitToTile({5, 5}, &Occupant);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({1, 1}, {5, 5}, 10, Path);

	TestFalse(TEXT("Path should fail"), bFound);
	return true;
}

GRID_TEST(PathAroundObstacleTest)

bool PathAroundObstacleTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity Blocker;

	Grid.MoveUnitToTile({2, 1}, &Blocker);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({1, 1}, {3, 1}, 10, Path);
	TestTrue(TEXT("Path should exist"), bFound);

	bool bContainsBlockedTile = std::ranges::find(Path, FGrid::FGridCoordinate(2, 1)) != Path.end();
	TestFalse(TEXT("Path should avoid blocker"), bContainsBlockedTile);
	return true;
}

GRID_TEST(PathImpossibleTest)

bool PathImpossibleTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	FGridEntity A;
	FGridEntity B;
	FGridEntity C;

	Grid.MoveUnitToTile({1, 0}, &A);
	Grid.MoveUnitToTile({1, 1}, &B);
	Grid.MoveUnitToTile({1, 2}, &C);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetPath({0, 1}, {2, 1}, 3, Path);

	TestFalse(TEXT("Path should not exist"), bFound);

	return true;
}

GRID_TEST(PathOptimalLengthTest)

bool PathOptimalLengthTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Path;

	const bool bFound = Grid.GetPath({0, 0}, {5, 5}, kManhattanDistance + 5, Path);
	TestTrue(TEXT("Path should exist"), bFound);

	TestEqual(TEXT("Shortest path length"), static_cast<int32>(Path.size()), kManhattanDistance + 1);

	return true;
}

GRID_TEST(WeightedPathSameTileTest)

bool WeightedPathSameTileTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({5, 5}, {5, 5}, Path, 5, true);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path should contain one node"), static_cast<int32>(Path.size()), 1);

	if (Path.size() == 1)
	{
		TestEqual(TEXT("X"), Path[0].x, 5);
		TestEqual(TEXT("Y"), Path[0].y, 5);
	}

	return true;
}

GRID_TEST(WeightedPathHorizontalTest)

bool WeightedPathHorizontalTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({1, 1}, {4, 1}, Path, 5, true);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path length"), static_cast<int32>(Path.size()), 4);
	if (Path.size() == 4)
	{
		TestEqual(TEXT("Start X"), Path.front().x, 1);
		TestEqual(TEXT("End X"), Path.back().x, 4);
	}

	return true;
}

GRID_TEST(WeightedPathVerticalTest)

bool WeightedPathVerticalTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({3, 2}, {3, 6}, Path, 6, true);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path length"), static_cast<int32>(Path.size()), 5);
	return true;
}

GRID_TEST(WeightedPathAdjacentTest)

bool WeightedPathAdjacentTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({5, 5}, {6, 5}, Path, 5, true);
	TestTrue(TEXT("Path should exist"), bFound);
	TestEqual(TEXT("Path should contain start and end"), static_cast<int32>(Path.size()), 2);
	return true;
}

GRID_TEST(WeightedPathInvalidStartTest)

bool WeightedPathInvalidStartTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({-1, 0}, {5, 5}, Path, 3, true);
	TestFalse(TEXT("Path should fail"), bFound);
	TestEqual(TEXT("Path should be empty"), static_cast<int32>(Path.size()), 0);
	return true;
}

GRID_TEST(WeightedPathInvalidEndTest)

bool WeightedPathInvalidEndTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({5, 5}, {50, 50}, Path, 50, true);
	TestFalse(TEXT("Path should fail"), bFound);
	return true;
}

GRID_TEST(WeightedPathBlockedDestinationTest)

bool WeightedPathBlockedDestinationTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity Occupant;
	Grid.MoveUnitToTile({5, 5}, &Occupant);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({1, 1}, {5, 5}, Path, 10, true);

	TestFalse(TEXT("Path should fail"), bFound);
	return true;
}

GRID_TEST(WeightedPathAroundObstacleTest)

bool WeightedPathAroundObstacleTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity Blocker;

	Grid.MoveUnitToTile({2, 1}, &Blocker);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({1, 1}, {3, 1}, Path, 10, true);
	TestTrue(TEXT("Path should exist"), bFound);

	bool bContainsBlockedTile = std::ranges::find(Path, FGrid::FGridCoordinate(2, 1)) != Path.end();
	TestFalse(TEXT("Path should avoid blocker"), bContainsBlockedTile);
	return true;
}

GRID_TEST(WeightedPathImpossibleTest)

bool WeightedPathImpossibleTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	FGridEntity A;
	FGridEntity B;
	FGridEntity C;

	Grid.MoveUnitToTile({1, 0}, &A);
	Grid.MoveUnitToTile({1, 1}, &B);
	Grid.MoveUnitToTile({1, 2}, &C);

	std::vector<FGrid::FGridCoordinate> Path;
	const bool bFound = Grid.GetWeightedPath({0, 1}, {2, 1}, Path, 3, true);

	TestFalse(TEXT("Path should not exist"), bFound);

	return true;
}

GRID_TEST(WeightedPathOptimalLengthTest)

bool WeightedPathOptimalLengthTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Path;

	const bool bFound = Grid.GetWeightedPath({0, 0}, {5, 5}, Path, kManhattanDistance + 5, true);
	TestTrue(TEXT("Path should exist"), bFound);

	TestEqual(TEXT("Shortest path length"), static_cast<int32>(Path.size()), kManhattanDistance + 1);

	return true;
}

GRID_TEST(WeightedPathPrefersCheaperRoute)

bool WeightedPathPrefersCheaperRoute::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	Grid.SetTileWeight(2, 0, 100);
	std::vector<FGrid::FGridCoordinate> Path;
	bool bFound = Grid.GetWeightedPath(
		{0, 0},
		{3, 0},
		Path,
		200, true);

	TestTrue(TEXT("Path should exist"), bFound);

	bool bUsesExpensiveTile = std::ranges::find(Path, FGrid::FGridCoordinate(2, 0)) != Path.end();
	TestFalse(TEXT("Path should avoid expensive tile"), bUsesExpensiveTile);
	return true;
}

GRID_TEST(WeightedNeighboursRangeZero)

bool WeightedNeighboursRangeZero::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({5, 5}, Tiles, 0, true);

	TestEqual(TEXT("Only start tile"), static_cast<int32>(Tiles.size()), 1);
	TestTrue(TEXT("Contains start"), TestsHelper::ContainsTile(Tiles, {5, 5}));
	return true;
}

GRID_TEST(WeightedNeighboursRangeOne)

bool WeightedNeighboursRangeOne::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({5, 5}, Tiles, 1, true);

	TestEqual(TEXT("Reachable tile count"), static_cast<int32>(Tiles.size()), 5);

	TestTrue(TEXT("Center"), TestsHelper::ContainsTile(Tiles, {5, 5}));
	TestTrue(TEXT("Up"), TestsHelper::ContainsTile(Tiles, {5, 6}));
	TestTrue(TEXT("Down"), TestsHelper::ContainsTile(Tiles, {5, 4}));
	TestTrue(TEXT("Left"), TestsHelper::ContainsTile(Tiles, {4, 5}));
	TestTrue(TEXT("Right"), TestsHelper::ContainsTile(Tiles, {6, 5}));

	return true;
}

GRID_TEST(WeightedNeighboursBlockedTile)

bool WeightedNeighboursBlockedTile::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	FGridEntity Blocker;

	Grid.MoveUnitToTile({6, 5}, &Blocker);

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({5, 5}, Tiles, 1, true);

	TestFalse(TEXT("Blocked tile should not appear"), TestsHelper::ContainsTile(Tiles, {6, 5}));

	return true;
}

GRID_TEST(WeightedNeighboursHeavyTileOutsideRange)

bool WeightedNeighboursHeavyTileOutsideRange::RunTest(const FString& Parameters)
{
	FGrid Grid(2, 1);

	Grid.SetTileWeight(1, 0, 10);

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({0, 0}, Tiles, 5, true);

	TestFalse(TEXT("Heavy tile unreachable"), TestsHelper::ContainsTile(Tiles, {1, 0}));

	return true;
}

GRID_TEST(WeightedNeighboursHeavyTileWithinRange)

bool WeightedNeighboursHeavyTileWithinRange::RunTest(const FString& Parameters)
{
	FGrid Grid(2, 1);

	Grid.SetTileWeight(1, 0, 3);

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({0, 0}, Tiles, 4, true);

	TestTrue(TEXT("Heavy tile reachable"), TestsHelper::ContainsTile(Tiles, {1, 0}));

	return true;
}

GRID_TEST(WeightedNeighboursAlternativeRoute)

bool WeightedNeighboursAlternativeRoute::RunTest(const FString& Parameters)
{
	FGrid Grid(3, 2);

	Grid.SetTileWeight(1, 0, 100);

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({0, 0}, Tiles, 4, true);

	TestTrue(TEXT("Target reachable via alternate path"), TestsHelper::ContainsTile(Tiles, {2, 1}));

	return true;
}

GRID_TEST(WeightedNeighboursCorner)

bool WeightedNeighboursCorner::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({0, 0}, Tiles, 1, true);

	TestEqual(TEXT("Corner reachable count"), static_cast<int32>(Tiles.size()), 3);

	TestTrue(TEXT("Center"), TestsHelper::ContainsTile(Tiles, {0, 0}));
	TestTrue(TEXT("Right"), TestsHelper::ContainsTile(Tiles, {1, 0}));
	TestTrue(TEXT("Up"), TestsHelper::ContainsTile(Tiles, {0, 1}));

	return true;
}

GRID_TEST(WeightedNeighboursRadiusTwo)

bool WeightedNeighboursRadiusTwo::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({5, 5}, Tiles, 2, true);

	TestEqual(TEXT("Reachable count"), static_cast<int32>(Tiles.size()), 13);

	return true;
}

GRID_TEST(WeightedNeighboursSurrounded)

bool WeightedNeighboursSurrounded::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	FGridEntity A;
	FGridEntity B;
	FGridEntity C;
	FGridEntity D;

	Grid.MoveUnitToTile({5, 6}, &A);
	Grid.MoveUnitToTile({5, 4}, &B);
	Grid.MoveUnitToTile({4, 5}, &C);
	Grid.MoveUnitToTile({6, 5}, &D);

	std::vector<FGrid::FGridCoordinate> Tiles;

	Grid.GetWeightedNeighbours({5, 5}, Tiles, 10, true);

	TestEqual(TEXT("Only start tile reachable"), static_cast<int32>(Tiles.size()), 1);
	TestTrue(TEXT("Contains start"), TestsHelper::ContainsTile(Tiles, {5, 5}));
	return true;
}

GRID_TEST(WeightedDistanceSameTileTest)

bool WeightedDistanceSameTileTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Distance to self"), Grid.GetWeightedDistance({5, 5}, {5, 5}, true), 0);

	return true;
}

GRID_TEST(WeightedDistanceAdjacentTest)

bool WeightedDistanceAdjacentTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("One move costs one"), Grid.GetWeightedDistance({5, 5}, {6, 5}, true), 1);

	return true;
}

GRID_TEST(WeightedDistanceHorizontalTest)

bool WeightedDistanceHorizontalTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Three horizontal moves"), Grid.GetWeightedDistance({1, 1}, {4, 1}, true), 3);

	return true;
}

GRID_TEST(WeightedDistanceManhattanTest)

bool WeightedDistanceManhattanTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Open grid distance"), Grid.GetWeightedDistance({0, 0}, {5, 5}, true), 10);

	return true;
}

GRID_TEST(WeightedDistanceInvalidStartTest)

bool WeightedDistanceInvalidStartTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Invalid start"), Grid.GetWeightedDistance({-1, 0}, {5, 5}, true), -1);

	return true;
}

GRID_TEST(WeightedDistanceInvalidDestinationTest)

bool WeightedDistanceInvalidDestinationTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Invalid destination"), Grid.GetWeightedDistance({5, 5}, {100, 100}, true), -1);

	return true;
}

GRID_TEST(WeightedDistanceHeavyTileTest)

bool WeightedDistanceHeavyTileTest::RunTest(const FString& Parameters)
{
	FGrid Grid(2, 1);

	Grid.SetTileWeight(1, 0, 5);

	// 1 move + weight 5
	TestEqual(TEXT("Cost should include tile weight"), Grid.GetWeightedDistance({0, 0}, {1, 0}, true), 6);

	return true;
}

GRID_TEST(WeightedDistancePrefersCheaperRouteTest)

bool WeightedDistancePrefersCheaperRouteTest::RunTest(const FString& Parameters)
{
	FGrid Grid(4, 2);

	Grid.SetTileWeight(1, 0, 100);

	TestEqual(TEXT("Should route around expensive tile"), Grid.GetWeightedDistance({0, 0}, {3, 0}, true), 5);

	return true;
}

GRID_TEST(TileTagDefaultIsZeroTest)

bool TileTagDefaultIsZeroTest::RunTest(const FString& Parameters)
{
	const FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Fresh tile has tag 0"), Grid.GetTileTag(0, 0), 0);
	TestEqual(TEXT("Fresh tile data has tag 0"), Grid.TryGetTile(5, 5)->tag, 0);

	return true;
}

GRID_TEST(TileTagSetGetTest)

bool TileTagSetGetTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	Grid.SetTileTag(3, 4, 7);
	Grid.SetTileTag(9, 9, -2);

	TestEqual(TEXT("Tag read back"), Grid.GetTileTag(3, 4), 7);
	TestEqual(TEXT("Negative tag read back"), Grid.GetTileTag(9, 9), -2);
	TestEqual(TEXT("Tag is exposed on the tile"), Grid.TryGetTile(3, 4)->tag, 7);
	TestEqual(TEXT("Neighbour untouched"), Grid.GetTileTag(4, 3), 0);

	Grid.SetTileTag(3, 4, 0);
	TestEqual(TEXT("Tag can be cleared"), Grid.GetTileTag(3, 4), 0);

	return true;
}

GRID_TEST(TileTagOutOfBoundsTest)

bool TileTagOutOfBoundsTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	TestEqual(TEXT("Negative coords return 0"), Grid.GetTileTag(-1, -1), 0);
	TestEqual(TEXT("Past width returns 0"), Grid.GetTileTag(10, 0), 0);
	TestEqual(TEXT("Past height returns 0"), Grid.GetTileTag(0, 10), 0);

	// Must not crash nor write anywhere.
	Grid.SetTileTag(-1, 0, 5);
	Grid.SetTileTag(10, 10, 5);
	Grid.SetTile(100, 100, 3, 5);

	TestEqual(TEXT("Still 0 out of bounds"), Grid.GetTileTag(10, 10), 0);
	TestEqual(TEXT("In-bounds tiles unaffected"), Grid.GetTileTag(0, 0), 0);

	return true;
}

GRID_TEST(TileSetWeightAndTagTest)

bool TileSetWeightAndTagTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	Grid.SetTile(2, 3, 4, 9);

	const FGrid::FTileData* Tile = Grid.TryGetTile(2, 3);
	TestEqual(TEXT("Weight set"), static_cast<int32>(Tile->weight), 4);
	TestEqual(TEXT("Tag set"), Tile->tag, 9);
	TestEqual(TEXT("Tag via getter"), Grid.GetTileTag(2, 3), 9);

	return true;
}

GRID_TEST(TileTagDoesNotAffectPathingTest)

bool TileTagDoesNotAffectPathingTest::RunTest(const FString& Parameters)
{
	FGrid Plain = TestsHelper::CreateTestGrid();
	FGrid Tagged = TestsHelper::CreateTestGrid();

	// Tag every tile, including a wall of tags across the straight route.
	for (int32 y = 0; y < 10; ++y)
	{
		for (int32 x = 0; x < 10; ++x)
		{
			Tagged.SetTileTag(x, y, 1 + x + y);
		}
	}

	std::vector<FGrid::FGridCoordinate> PlainPath;
	std::vector<FGrid::FGridCoordinate> TaggedPath;
	TestTrue(TEXT("Plain path"), Plain.GetPath({0, 0}, {5, 5}, 20, PlainPath));
	TestTrue(TEXT("Tagged path"), Tagged.GetPath({0, 0}, {5, 5}, 20, TaggedPath));
	TestTrue(TEXT("BFS path identical"), PlainPath == TaggedPath);

	TestTrue(TEXT("Plain weighted path"), Plain.GetWeightedPath({0, 0}, {5, 5}, PlainPath, 20, true));
	TestTrue(TEXT("Tagged weighted path"), Tagged.GetWeightedPath({0, 0}, {5, 5}, TaggedPath, 20, true));
	TestTrue(TEXT("Weighted path identical"), PlainPath == TaggedPath);

	TestEqual(TEXT("Weighted distance unchanged"),
	          Tagged.GetWeightedDistance({0, 0}, {5, 5}, true), Plain.GetWeightedDistance({0, 0}, {5, 5}, true));

	std::vector<FGrid::FGridCoordinate> PlainArea;
	std::vector<FGrid::FGridCoordinate> TaggedArea;
	Plain.GetWeightedNeighbours({5, 5}, PlainArea, 3, true);
	Tagged.GetWeightedNeighbours({5, 5}, TaggedArea, 3, true);
	TestEqual(TEXT("Reachable area size unchanged"), static_cast<int32>(TaggedArea.size()),
	          static_cast<int32>(PlainArea.size()));

	return true;
}

GRID_TEST(TileTagDoesNotAffectBlockingOrSightTest)

bool TileTagDoesNotAffectBlockingOrSightTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();

	Grid.SetTileTag(2, 0, 5);
	Grid.SetTileTag(3, 0, 5);

	TestFalse(TEXT("Tagged tile is not blocked"), Grid.IsBlocked(2, 0));
	TestTrue(TEXT("Line of sight across tagged tiles (blocked check)"), Grid.HasLineOfSight({0, 0}, {5, 0}, true));
	TestTrue(TEXT("Line of sight across tagged tiles"), Grid.HasLineOfSight({0, 0}, {5, 0}, false));

	// Tagging does not unblock an impassable tile either.
	Grid.SetTile(4, 0, FGrid::kImpassableWeight, 5);
	TestTrue(TEXT("Impassable tile stays blocked"), Grid.IsBlocked(4, 0));
	TestFalse(TEXT("Impassable tile still blocks sight"), Grid.HasLineOfSight({0, 0}, {5, 0}, false));

	return true;
}

// ---- Line of fire (DLL feature 13) ----

GRID_TEST(LineOfFireOpenGridTest)

bool LineOfFireOpenGridTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	Grid.SetTile(4, 4, FGrid::kImpassableWeight, 4); // a river: impassable but sees through

	TestTrue(TEXT("Straight line"), Grid.HasLineOfFire({0, 0}, {9, 0}));
	TestTrue(TEXT("Diagonal line"), Grid.HasLineOfFire({0, 0}, {9, 9}));
	TestTrue(TEXT("Same tile"), Grid.HasLineOfFire({3, 3}, {3, 3}));
	TestTrue(TEXT("An impassable tile does not block fire"), Grid.HasLineOfFire({4, 0}, {4, 9}));
	TestFalse(TEXT("Start outside the grid"), Grid.HasLineOfFire({-1, 0}, {3, 3}));
	TestFalse(TEXT("End outside the grid"), Grid.HasLineOfFire({3, 3}, {3, 10}));
	TestFalse(TEXT("Line of fire is off by default"), Grid.IsLineOfFireEnabled());
	return true;
}

GRID_TEST(LineOfFireSightFlagTest)

bool LineOfFireSightFlagTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	TestFalse(TEXT("No tile blocks sight by default"), Grid.BlocksSight(5, 5));

	Grid.SetTileBlocksSight(5, 5, true);
	TestTrue(TEXT("Flag set"), Grid.BlocksSight(5, 5));
	TestEqual(TEXT("Weight untouched"), static_cast<int32>(Grid.TryGetTile(5, 5)->weight), 0);
	TestFalse(TEXT("The flag does not block movement"), Grid.IsBlocked(5, 5));

	Grid.SetTile(5, 5, 2, 9);
	TestTrue(TEXT("SetTile keeps the flag"), Grid.BlocksSight(5, 5));

	Grid.SetTileBlocksSight(-1, 5, true);
	Grid.SetTileBlocksSight(5, 10, true);
	TestFalse(TEXT("Outside the grid never blocks"), Grid.BlocksSight(-1, 5));
	TestFalse(TEXT("Outside the grid never blocks (2)"), Grid.BlocksSight(5, 10));

	Grid.SetTileBlocksSight(5, 5, false);
	TestFalse(TEXT("Flag cleared"), Grid.BlocksSight(5, 5));
	return true;
}

GRID_TEST(LineOfFirePillarShadowTest)

bool LineOfFirePillarShadowTest::RunTest(const FString& Parameters)
{
	// Shooter at (5,5), pillar right next to it at (5,4): the shadow is the three tiles behind and the one past them.
	FGrid Grid = TestsHelper::CreateTestGrid();
	Grid.SetTileBlocksSight(5, 4, true);
	const FGrid::FGridCoordinate shooter{5, 5};

	TestFalse(TEXT("Straight behind"), Grid.HasLineOfFire(shooter, {5, 3}));
	TestFalse(TEXT("Behind, left"), Grid.HasLineOfFire(shooter, {4, 3}));
	TestFalse(TEXT("Behind, right"), Grid.HasLineOfFire(shooter, {6, 3}));
	TestFalse(TEXT("Two behind"), Grid.HasLineOfFire(shooter, {5, 2}));
	TestTrue(TEXT("Beside the pillar"), Grid.HasLineOfFire(shooter, {4, 4}));
	TestTrue(TEXT("Past the pillar's corner"), Grid.HasLineOfFire(shooter, {3, 4}));
	TestTrue(TEXT("Away from the pillar"), Grid.HasLineOfFire(shooter, {5, 8}));
	TestTrue(TEXT("The pillar tile itself (end tiles never block)"), Grid.HasLineOfFire(shooter, {5, 4}));

	// A pillar further away casts a narrower shadow: (3,1) is hidden by the near pillar, not by the far one.
	TestFalse(TEXT("Near pillar hides (3,1)"), Grid.HasLineOfFire(shooter, {3, 1}));
	FGrid Far = TestsHelper::CreateTestGrid();
	Far.SetTileBlocksSight(5, 3, true);
	TestFalse(TEXT("Far pillar: straight behind"), Far.HasLineOfFire(shooter, {5, 1}));
	TestTrue(TEXT("Far pillar: (3,1) is visible"), Far.HasLineOfFire(shooter, {3, 1}));
	return true;
}

GRID_TEST(LineOfFireCornerRuleTest)

bool LineOfFireCornerRuleTest::RunTest(const FString& Parameters)
{
	// (0,0) -> (2,2) runs exactly through the corner shared by (0,0), (1,0), (0,1) and (1,1).
	FGrid One = TestsHelper::CreateTestGrid();
	One.SetTileBlocksSight(1, 0, true);
	TestTrue(TEXT("One pillar at the corner does not block"), One.HasLineOfFire({0, 0}, {2, 2}));

	FGrid Two = TestsHelper::CreateTestGrid();
	Two.SetTileBlocksSight(1, 0, true);
	Two.SetTileBlocksSight(0, 1, true);
	TestFalse(TEXT("Two diagonal pillars close the gap"), Two.HasLineOfFire({0, 0}, {2, 2}));
	TestFalse(TEXT("Two diagonal pillars, the other way"), Two.HasLineOfFire({2, 2}, {0, 0}));

	FGrid OnPath = TestsHelper::CreateTestGrid();
	OnPath.SetTileBlocksSight(1, 1, true);
	TestFalse(TEXT("A pillar on the diagonal blocks"), OnPath.HasLineOfFire({0, 0}, {2, 2}));
	return true;
}

GRID_TEST(LineOfFireIsSymmetricTest)

bool LineOfFireIsSymmetricTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	// A fixed scatter of pillars (about one tile in five).
	for (int32 y = 0; y < 10; ++y)
	{
		for (int32 x = 0; x < 10; ++x)
		{
			if ((x * 7 + y * 13) % 5 == 0)
			{
				Grid.SetTileBlocksSight(x, y, true);
			}
		}
	}

	int32 mismatches = 0;
	int32 blocked = 0;
	for (int32 a = 0; a < 100; ++a)
	{
		for (int32 b = 0; b < 100; ++b)
		{
			const FGrid::FGridCoordinate from{a % 10, a / 10};
			const FGrid::FGridCoordinate to{b % 10, b / 10};
			const bool there = Grid.HasLineOfFire(from, to);
			mismatches += there != Grid.HasLineOfFire(to, from) ? 1 : 0;
			blocked += there ? 0 : 1;
		}
	}
	TestEqual(TEXT("A sees B exactly when B sees A"), mismatches, 0);
	TestTrue(TEXT("The scatter blocks some lines"), blocked > 0);
	return true;
}

// ---- Corner fire (DLL feature 15) ----

GRID_TEST(FiringTilesCornerTest)

bool FiringTilesCornerTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	Grid.SetTileBlocksSight(5, 4, true);
	std::vector<FGrid::FGridCoordinate> tiles;

	Grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("Line of fire off: only the own tile"), static_cast<int32>(tiles.size()), 1);

	Grid.SetLineOfFireEnabled(true);
	Grid.GetFiringTiles({5, 5}, tiles);
	TestEqual(TEXT("Both ends of the pillar"), static_cast<int32>(tiles.size()), 3);
	TestTrue(TEXT("Own tile first"), !tiles.empty() && tiles[0] == FGrid::FGridCoordinate{5, 5});
	TestTrue(TEXT("Lean left"), TestsHelper::ContainsTile(tiles, {4, 5}));
	TestTrue(TEXT("Lean right"), TestsHelper::ContainsTile(tiles, {6, 5}));

	Grid.GetFiringTiles({5, 7}, tiles);
	TestEqual(TEXT("Not beside cover: only the own tile"), static_cast<int32>(tiles.size()), 1);

	Grid.SetTileBlocksSight(4, 4, true);  // the wall goes on to the left: no corner there
	Grid.GetFiringTiles({5, 5}, tiles);
	TestFalse(TEXT("No corner on the left"), TestsHelper::ContainsTile(tiles, {4, 5}));
	TestTrue(TEXT("The right end is still open"), TestsHelper::ContainsTile(tiles, {6, 5}));

	Grid.SetTileWeight(6, 5, FGrid::kImpassableWeight);
	Grid.GetFiringTiles({5, 5}, tiles);
	TestFalse(TEXT("Cannot lean onto an impassable tile"), TestsHelper::ContainsTile(tiles, {6, 5}));

	Grid.SetTileWeight(6, 5, 0);
	Grid.SetTileBlocksSight(6, 5, true);
	Grid.GetFiringTiles({5, 5}, tiles);
	TestFalse(TEXT("Cannot lean into a sight blocker"), TestsHelper::ContainsTile(tiles, {6, 5}));
	return true;
}

GRID_TEST(FindShotCornerTest)

bool FindShotCornerTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	Grid.SetTileBlocksSight(5, 4, true);
	Grid.SetLineOfFireEnabled(true);
	FGrid::FGridCoordinate fire{-1, -1};

	TestTrue(TEXT("Behind the pillar, from a corner"), Grid.FindShot({5, 5}, {5, 2}, 1, 4, fire));
	TestTrue(TEXT("Shot from a lean tile"), fire.y == 5 && fire.x != 5);
	TestFalse(TEXT("Range is counted from the lean tile: too short"), Grid.FindShot({5, 5}, {5, 2}, 1, 3, fire));
	TestTrue(TEXT("One tile more reach sideways"), Grid.FindShot({5, 5}, {1, 5}, 1, 3, fire));
	TestTrue(TEXT("From the left"), fire == FGrid::FGridCoordinate{4, 5});
	TestTrue(TEXT("In the open the own tile is used"), Grid.FindShot({5, 5}, {5, 8}, 1, 3, fire));
	TestTrue(TEXT("Own tile"), fire == FGrid::FGridCoordinate{5, 5});
	TestFalse(TEXT("Melee does not lean"), Grid.FindShot({5, 5}, {3, 5}, 1, 1, fire));
	return true;
}

GRID_TEST(RecordedPositionTest)

bool RecordedPositionTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity entity(1);
	FGrid::FGridCoordinate position{-1, -1};

	TestFalse(TEXT("No record for an unplaced entity"), Grid.TryGetRecordedPosition(&entity, position));
	TestTrue(TEXT("Position is left alone when there is no record"), position == FGrid::FGridCoordinate{-1, -1});
	TestFalse(TEXT("Null entity has no record"), Grid.TryGetRecordedPosition(nullptr, position));

	TestTrue(TEXT("Placed"), Grid.MoveUnitToTile({3, 4}, &entity));
	TestTrue(TEXT("Record found after a move"), Grid.TryGetRecordedPosition(&entity, position));
	TestTrue(TEXT("Record is the tile moved to"), position == FGrid::FGridCoordinate{3, 4});

	Grid.ClearUnits();
	TestFalse(TEXT("ClearUnits drops the record"), Grid.TryGetRecordedPosition(&entity, position));
	return true;
}

GRID_TEST(RestoreUnitPositionTest)

bool RestoreUnitPositionTest::RunTest(const FString& Parameters)
{
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity onTile(1);
	FGridEntity recordOnly(2);
	FGrid::FGridCoordinate position;

	Grid.RestoreUnitPosition(&onTile, {2, 2}, true);
	TestTrue(TEXT("On-tile restore records the position"), Grid.TryGetRecordedPosition(&onTile, position));
	TestTrue(TEXT("Position matches"), position == FGrid::FGridCoordinate{2, 2});
	TestTrue(TEXT("Tile points at the entity"), Grid.TryGetTile(2, 2)->unit == &onTile);
	TestTrue(TEXT("Tile is blocked by it"), Grid.IsBlocked(2, 2));

	Grid.RestoreUnitPosition(&recordOnly, {6, 6}, false);
	TestTrue(TEXT("Record-only restore records the position"), Grid.TryGetRecordedPosition(&recordOnly, position));
	TestTrue(TEXT("Record-only position matches"), position == FGrid::FGridCoordinate{6, 6});
	TestNull(TEXT("Tile does not point at it"), Grid.TryGetTile(6, 6)->unit);

	FGridEntity outside(3);
	Grid.RestoreUnitPosition(&outside, {-1, 50}, true);
	TestFalse(TEXT("Out of bounds is ignored"), Grid.TryGetRecordedPosition(&outside, position));
	Grid.RestoreUnitPosition(nullptr, {1, 1}, true);
	TestNull(TEXT("Null entity is ignored"), Grid.TryGetTile(1, 1)->unit);
	return true;
}

GRID_TEST(RestoreUnitPositionMovesTest)

bool RestoreUnitPositionMovesTest::RunTest(const FString& Parameters)
{
	// Restoring an entity that already has a record must release the tile it pointed at.
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity entity(1);
	FGrid::FGridCoordinate position;

	TestTrue(TEXT("Placed by a move"), Grid.MoveUnitToTile({1, 1}, &entity));
	TestTrue(TEXT("Restored elsewhere"), Grid.RestoreUnitPosition(&entity, {5, 5}, true));
	TestNull(TEXT("Old tile is free"), Grid.TryGetTile(1, 1)->unit);
	TestFalse(TEXT("Old tile is not blocked"), Grid.IsBlocked(1, 1));
	TestTrue(TEXT("New tile holds it"), Grid.TryGetTile(5, 5)->unit == &entity);
	TestTrue(TEXT("Record follows"), Grid.TryGetRecordedPosition(&entity, position) && position == FGrid::FGridCoordinate{5, 5});

	TestTrue(TEXT("Record only, elsewhere"), Grid.RestoreUnitPosition(&entity, {7, 2}, false));
	TestNull(TEXT("Tile of the earlier record is free"), Grid.TryGetTile(5, 5)->unit);
	TestNull(TEXT("Record-only target has no pointer"), Grid.TryGetTile(7, 2)->unit);
	TestTrue(TEXT("Record moved"), Grid.TryGetRecordedPosition(&entity, position) && position == FGrid::FGridCoordinate{7, 2});

	TestTrue(TEXT("Same tile again"), Grid.RestoreUnitPosition(&entity, {7, 2}, true));
	TestTrue(TEXT("Now on the tile"), Grid.TryGetTile(7, 2)->unit == &entity);
	return true;
}

GRID_TEST(RestoreUnitPositionOccupiedTest)

bool RestoreUnitPositionOccupiedTest::RunTest(const FString& Parameters)
{
	// A tile that holds another unit is refused and nothing changes.
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity first(1);
	FGridEntity second(2);
	FGrid::FGridCoordinate position;

	TestTrue(TEXT("First placed"), Grid.RestoreUnitPosition(&first, {2, 2}, true));
	TestTrue(TEXT("Second placed elsewhere"), Grid.RestoreUnitPosition(&second, {4, 4}, true));

	TestFalse(TEXT("Occupied tile is refused"), Grid.RestoreUnitPosition(&second, {2, 2}, true));
	TestTrue(TEXT("First still holds the tile"), Grid.TryGetTile(2, 2)->unit == &first);
	TestTrue(TEXT("Second stays where it was"), Grid.TryGetTile(4, 4)->unit == &second);
	TestTrue(TEXT("Second's record unchanged"), Grid.TryGetRecordedPosition(&second, position) && position == FGrid::FGridCoordinate{4, 4});

	TestTrue(TEXT("A record-only restore may share the coordinate"), Grid.RestoreUnitPosition(&second, {2, 2}, false));
	TestTrue(TEXT("First still holds the tile after it"), Grid.TryGetTile(2, 2)->unit == &first);
	TestNull(TEXT("Second's old tile is free"), Grid.TryGetTile(4, 4)->unit);

	TestTrue(TEXT("The holder may be restored onto its own tile"), Grid.RestoreUnitPosition(&first, {2, 2}, true));
	TestTrue(TEXT("Still there"), Grid.TryGetTile(2, 2)->unit == &first);
	return true;
}

GRID_TEST(RemoveUnitFromTileKeepsRecordTest)

bool RemoveUnitFromTileKeepsRecordTest::RunTest(const FString& Parameters)
{
	// The state codec relies on this: a withdrawn unit has a position record and no tile.
	FGrid Grid = TestsHelper::CreateTestGrid();
	FGridEntity entity(1);
	FGrid::FGridCoordinate position;

	TestTrue(TEXT("Placed"), Grid.MoveUnitToTile({3, 3}, &entity));
	Grid.RemoveUnitFromTile(&entity);
	TestNull(TEXT("Tile is free"), Grid.TryGetTile(3, 3)->unit);
	TestTrue(TEXT("Record stays"), Grid.TryGetRecordedPosition(&entity, position));
	TestTrue(TEXT("Record is the old tile"), position == FGrid::FGridCoordinate{3, 3});
	return true;
}
