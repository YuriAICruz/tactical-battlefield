// GridStandaloneTests: proves Grid.dll works with nothing else linked (no Battlefield.dll, no test framework).
// Only the public Grid headers are used. Exit code 0 = all checks passed.
#include "Core/Grid.h"
#include "Core/GridEntity.h"
#include "Enums/Teams.h"
#include "Math/GridMath.h"
#include "Platform/GridLog.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{
int gChecks = 0;
int gFailures = 0;

void Check(bool condition, const char* what, int line)
{
	++gChecks;
	if (!condition)
	{
		++gFailures;
		std::printf("FAILED line %d: %s\n", line, what);
	}
}

// Variadic so expressions with a comma inside braces (Coord{2, 2}) stay one argument.
#define CHECK(...) Check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

using Coord = FGrid::FGridCoordinate;

int gSinkCalls = 0;
ELogVerbosity gSinkVerbosity = ELogVerbosity::Log;
std::string gSinkMessage;

void TestSink(ELogVerbosity verbosity, const char* message)
{
	++gSinkCalls;
	gSinkVerbosity = verbosity;
	gSinkMessage = message;
}

void TestBounds()
{
	FGrid grid(10, 8);
	CHECK(grid.GetWidth() == 10);
	CHECK(grid.GetHeight() == 8);
	CHECK(grid.IsValid(9, 7));
	CHECK(!grid.IsValid(10, 7));
	CHECK(!grid.IsValid(-1, 0));
	CHECK(grid.TryGetTile(-1, -1) == nullptr);
	CHECK(grid.TryGetTile(3, 4) != nullptr);
}

void TestPathAroundWall()
{
	FGrid grid(10, 10);
	for (int y = 0; y < 10; ++y)
	{
		if (y != 3)
		{
			grid.SetTileWeight(4, y, FGrid::kImpassableWeight);
		}
	}

	std::vector<Coord> path;
	CHECK(grid.GetPath({1, 1}, {4, 1}, 5, path) == false); // (4,1) is part of the wall
	CHECK(grid.GetPath({1, 3}, {7, 3}, 10, path));
	bool crossesGap = false;
	for (const Coord& c : path)
	{
		crossesGap = crossesGap || c == Coord{4, 3};
	}
	CHECK(crossesGap);
}

void TestUnitPlacementAndTeams()
{
	FGrid grid(10, 10);
	FGridEntity player(1);
	FGridEntity enemy(2);
	player.SetTeam(ETeams::Player);
	enemy.SetTeam(ETeams::Enemy);

	CHECK(grid.MoveUnitToTile({2, 2}, &player));
	CHECK(grid.MoveUnitToTile({3, 2}, &enemy));
	CHECK(grid.IsBlocked(2, 2));
	CHECK(grid.GetUnitPosition(&player) == Coord{2, 2});

	std::vector<const FGridEntity*> found;
	grid.GetUnitsOnArea({{2, 2}, {3, 2}}, found, ETeams::Enemy);
	CHECK(found.size() == 1 && found[0] == &enemy);

	// Pass-through: the player can cross a player-team tile but not the enemy's.
	FGridEntity ally(3);
	ally.SetTeam(ETeams::Player);
	CHECK(grid.MoveUnitToTile({5, 5}, &ally));
	const int32 blocked = grid.GetWeightedDistance({5, 4}, {5, 6}, true, ETeams::Null);
	const int32 crossed = grid.GetWeightedDistance({5, 4}, {5, 6}, true, ETeams::Player);
	CHECK(crossed == 2);
	CHECK(blocked == 4);

	grid.RemoveUnitFromTile(&player);
	CHECK(!grid.IsBlocked(2, 2));
}

void TestLineOfFire()
{
	FGrid grid(10, 10);
	grid.SetTileBlocksSight(5, 5, true);
	CHECK(!grid.HasLineOfFire({2, 5}, {8, 5}));
	CHECK(grid.HasLineOfFire({2, 4}, {8, 4}));
	CHECK(grid.HasLineOfFire({2, 5}, {8, 5}) == grid.HasLineOfFire({8, 5}, {2, 5}));
	CHECK(!grid.HasLineOfFire({-1, 0}, {8, 5}));
}

void TestRecordedPosition()
{
	FGrid grid(10, 10);
	FGridEntity entity(1);
	Coord position{-1, -1};

	CHECK(!grid.TryGetRecordedPosition(&entity, position));
	grid.RestoreUnitPosition(&entity, {4, 6}, true);
	CHECK(grid.TryGetRecordedPosition(&entity, position));
	CHECK(position == Coord{4, 6});
	CHECK(grid.TryGetTile(4, 6)->unit == &entity);
	grid.ClearUnits();
	CHECK(!grid.TryGetRecordedPosition(&entity, position));
}

void TestRestoreContract()
{
	FGrid grid(10, 10);
	FGridEntity a(1);
	FGridEntity b(2);
	Coord position;

	// Restoring an entity that has a record releases its old tile.
	CHECK(grid.MoveUnitToTile({1, 1}, &a));
	CHECK(grid.RestoreUnitPosition(&a, {5, 5}, true));
	CHECK(grid.TryGetTile(1, 1)->unit == nullptr);
	CHECK(grid.TryGetTile(5, 5)->unit == &a);

	// A tile that holds another unit is refused and nothing changes.
	CHECK(grid.RestoreUnitPosition(&b, {8, 8}, true));
	CHECK(!grid.RestoreUnitPosition(&b, {5, 5}, true));
	CHECK(grid.TryGetTile(5, 5)->unit == &a);
	CHECK(grid.TryGetTile(8, 8)->unit == &b);
	CHECK(grid.TryGetRecordedPosition(&b, position) && position == Coord{8, 8});

	// Null and out of bounds change nothing.
	CHECK(!grid.RestoreUnitPosition(nullptr, {2, 2}, true));
	CHECK(!grid.RestoreUnitPosition(&b, {10, 0}, true));
	CHECK(grid.TryGetRecordedPosition(&b, position) && position == Coord{8, 8});

	// A removed unit keeps its record (what the state codec relies on for withdrawn units).
	grid.RemoveUnitFromTile(&a);
	CHECK(grid.TryGetTile(5, 5)->unit == nullptr);
	CHECK(grid.TryGetRecordedPosition(&a, position) && position == Coord{5, 5});
}

void TestWorldConversion()
{
	const FUintVector offset(0, 0, 0);
	const Coord back = FGridMath::WorldToGrid(FGridMath::GridToWorld(3, 4, 100.f, offset), 100.f, offset);
	CHECK(back == Coord{3, 4});
}

void TestLogSink()
{
	FGridLog::SetSink(&TestSink);
	CHECK(FGridLog::GetSink() == &TestSink);

	FGrid grid(4, 4);
	FGridEntity entity(1);
	gSinkCalls = 0;
	CHECK(!grid.MoveUnitToTile({99, 99}, &entity)); // logs an error through Grid.dll's own sink
	CHECK(gSinkCalls == 1);
	CHECK(gSinkVerbosity == ELogVerbosity::Error);
	CHECK(gSinkMessage.find("invalid coord") != std::string::npos);

	FGridLog::SetSink(nullptr);
	gSinkCalls = 0;
	CHECK(!grid.MoveUnitToTile({99, 99}, &entity));
	CHECK(gSinkCalls == 0); // silent again
}
} // namespace

int main()
{
	TestBounds();
	TestPathAroundWall();
	TestUnitPlacementAndTeams();
	TestLineOfFire();
	TestRecordedPosition();
	TestRestoreContract();
	TestWorldConversion();
	TestLogSink();

	std::printf("%d checks, %d failed\n", gChecks, gFailures);
	return gFailures == 0 ? 0 : 1;
}
