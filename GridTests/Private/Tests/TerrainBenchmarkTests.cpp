// Phase 13 of docs/features/37: G28, large elevation grids. Timings are printed, not asserted; run with
// --filter Benchmark in a Release build.
#include "Tests/GridTestsHelper.h"
#include "Core/TerrainCodec.h"
#include <chrono>
#include <cstdio>

namespace
{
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
}

GRID_TEST(Benchmark, G28_LargeElevationGrid)
{
	constexpr int32 kSize = 1024;
	FHeightMap map(kSize, kSize, 0.25f);
	for (int32 y = 0; y <= kSize; ++y)
	{
		for (int32 x = 0; x <= kSize; ++x)
		{
			map.SetCorner(x, y, static_cast<int16>((x * 7 + y * 13) % 41));
		}
	}
	float sum = 0.0f;
	Measure("sample a height", 200000, [&](int32 i)
	{
		sum += map.Sample((i % kSize) + 0.3f, ((i * 31) % kSize) + 0.7f);
	});
	TestTrue(TEXT("Sampled"), sum > 0.0f);

	FTerrainHistory history;
	const std::vector<int16> original = map.GetCorners();
	bool committed = true;
	Measure("edit 16 cells, commit on 1024x1024", 20, [&](int32 i)
	{
		FTerrainEditSession session(map);
		std::vector<FHeightMap::FCoord> cells;
		for (int32 n = 0; n < 16; ++n)
		{
			cells.push_back({i * 16 + n, i * 16});
		}
		session.Raise(cells, 1);
		committed = session.Commit(map, &history) && committed;
	});
	TestTrue(TEXT("Committed"), committed);
	bool undone = true;
	Measure("undo", 20, [&](int32) { undone = history.Undo(map) && undone; });
	TestTrue(TEXT("Undone"), undone);
	TestTrue(TEXT("Ground restored"), map.GetCorners() == original);

	FLandscape land{FHeightMap(256, 256)};
	for (int32 i = 0; i < 50; ++i)
	{
		FLandform hill;
		hill.id = i + 1;
		hill.x = static_cast<float>((i * 37) % 256);
		hill.y = static_cast<float>((i * 91) % 256);
		hill.radiusX = 12;
		hill.radiusY = 12;
		hill.height = 8;
		land.Add(hill);
	}
	TestEqual(TEXT("All added"), land.GetLandforms().size(), size_t{50});
	Measure("compose 50 landforms, 256x256", 5, [&](int32) { land.Compose(); });

	std::vector<uint8> bytes;
	Measure("save 1024x1024 heights", 5, [&](int32) { bytes = FTerrainCodec::Save(map); });
	FHeightMap loaded;
	Measure("load 1024x1024 heights", 5, [&](int32) { FTerrainCodec::Load(bytes, loaded); });
	TestTrue(TEXT("Round trip"), loaded.GetCorners() == map.GetCorners());
	return true;
}
