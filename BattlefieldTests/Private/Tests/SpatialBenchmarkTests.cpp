// Phase 13 of docs/features/37: B60, large battlefield performance. The timings are printed, not asserted (they
// depend on the machine); run with --filter Benchmark in a Release build. What is asserted is that the large case
// stays correct.
#include "Tests/SpatialTestsHelper.h"
#include "Spatial/BattlefieldCodec.h"
#include <chrono>
#include <cstdio>
#include <thread>

namespace
{
	constexpr int32 kSize = 200;

	template <typename F>
	void Measure(const char* what, int32 times, F&& run)
	{
		const auto start = std::chrono::steady_clock::now();
		for (int32 i = 0; i < times; ++i)
		{
			run(i);
		}
		const std::chrono::duration<double, std::micro> spent = std::chrono::steady_clock::now() - start;
		std::printf("  bench %-34s %7d x %12.2f us\n", what, times, spent.count() / times);
	}

	// 200 x 200 with 4000 objects, 400 units and 200 zones.
	FBattlefield Large()
	{
		FBattlefield field = Field(kSize, kSize);
		for (int32 i = 0; i < 4000; ++i)
		{
			FEnvironmentObject object;
			object.id = i + 1;
			object.origin = {0, (i % 100) * 2, (i / 100) * 4 + 1};
			object.cover = ECover::Half;
			object.blocksSight = i % 7 == 0;
			field.AddObject(object);
		}
		for (int32 i = 0; i < 400; ++i)
		{
			field.RegisterUnit(Unit(i + 1, (i % 50) * 4, (i / 50) * 4 + 2,
			                        i % 2 == 0 ? ETeams::Player : ETeams::Enemy));
		}
		for (int32 i = 0; i < 200; ++i)
		{
			FDeploymentZone zone;
			zone.id = i + 1;
			zone.teams = ETeams::Player;
			zone.cells = {{i, 199}};
			field.AddZone(zone);
		}
		return field;
	}
}

SPATIAL_TEST(Benchmark, B60_LargeBattlefield)
{
	std::unique_ptr<FBattlefield> built;
	Measure("build 200x200, 4000 obj, 400 units", 1,
	        [&](int32) { built = std::unique_ptr<FBattlefield>(new FBattlefield(Large())); }); // no copy
	FBattlefield& field = *built;
	TestEqual(TEXT("Units"), field.GetUnitIds().size(), size_t{400});
	int32 objects = 0;
	for (int32 i = 1; i <= 4000; ++i)
	{
		objects += field.GetObject(i) != nullptr ? 1 : 0;
	}
	TestEqual(TEXT("Objects"), objects, 4000);
	TestEqual(TEXT("Zones"), field.GetZonesOfTeam(ETeams::Player).size(), size_t{200});

	std::vector<uint32> found;
	Measure("units in radius 10", 2000, [&](int32 i)
	{
		field.GetUnitsInRadius({0, i % kSize, (i * 7) % kSize}, 10, EDistanceMetric::Manhattan, found);
	});
	Measure("line of sight across the map", 2000, [&](int32 i)
	{
		field.HasLineOfSight({0, 0, i % kSize}, {0, kSize - 1, (i * 3) % kSize});
	});
	Measure("zones at a cell (200 zones)", 20000, [&](int32 i) { field.GetZonesAt({0, i % kSize, 199}); });

	std::vector<FSpot> reach;
	Measure("reachable, budget 12", 200, [&](int32 i)
	{
		field.GetReachable(i % 400 + 1, 12.0f, FMoveRules{}, reach);
	});
	FPathResult path;
	int32 paths = 0;
	Measure("path across the map", 20, [&](int32 i)
	{
		paths += field.FindPath(i % 50 + 1, {0, i * 4 + 1, kSize - 2}, path) ? 1 : 0;
	});
	TestEqual(TEXT("All paths found"), paths, 20);

	int32 moved = 0;
	Measure("move a unit and back", 4000, [&](int32 i)
	{
		const uint32 id = i % 400 + 1;
		const FSpot home = field.GetUnit(id)->origin;
		moved += field.MoveUnit(id, {0, home.x + 1, home.y}) ? 1 : 0;
		field.MoveUnit(id, home);
	});
	TestEqual(TEXT("All moved"), moved, 4000);
	Measure("flat 8x8 areas, whole map", 3, [&](int32) { field.FindFlatAreas(0, 8, 8); });
	Measure("copy", 20, [&](int32) { const FBattlefield copy = field; });

	std::vector<uint8> bytes;
	Measure("save", 5, [&](int32) { bytes = FBattlefieldCodec::Save(field); });
	FBattlefield loaded;
	bool ok = false;
	Measure("load", 5, [&](int32) { ok = FBattlefieldCodec::Load(bytes, loaded); });
	TestTrue(TEXT("Loads"), ok);
	TestTrue(TEXT("Consistent"), Consistent(loaded));
	return true;
}

SPATIAL_TEST(Benchmark, B60_ConcurrentModifications)
{
	// A battlefield is one value: each thread changes its own copy while the original is left alone.
	const FBattlefield source = Large();
	const std::vector<uint8> before = FBattlefieldCodec::Save(source);
	std::vector<FBattlefield> copies(4, source);
	const auto shuffle = [](FBattlefield& field, int32& moved)
	{
		for (int32 i = 0; i < 1000; ++i)
		{
			const uint32 id = i % 400 + 1;
			const FSpot at = field.GetUnit(id)->origin;
			moved += field.MoveUnit(id, {0, at.x + (i / 400 % 2 == 0 ? 1 : -1), at.y}) ? 1 : 0;
		}
	};
	std::vector<int32> moved(copies.size(), 0);
	Measure("4 threads x 1000 moves", 1, [&](int32)
	{
		std::vector<std::jthread> threads;
		for (size_t i = 0; i < copies.size(); ++i)
		{
			threads.emplace_back([&, i] { shuffle(copies[i], moved[i]); });
		}
	});
	TestTrue(TEXT("Every move worked"), moved == std::vector<int32>(copies.size(), 1000));
	FBattlefield alone = source;
	int32 movedAlone = 0;
	shuffle(alone, movedAlone);
	const std::vector<uint8> expected = FBattlefieldCodec::Save(alone);
	TestTrue(TEXT("Source untouched"), FBattlefieldCodec::Save(source) == before);
	for (const FBattlefield& copy : copies)
	{
		TestTrue(TEXT("Same result as one thread"), FBattlefieldCodec::Save(copy) == expected);
		TestTrue(TEXT("Consistent"), Consistent(copy));
	}
	return true;
}
