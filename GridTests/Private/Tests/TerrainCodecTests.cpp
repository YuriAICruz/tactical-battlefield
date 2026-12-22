// Phase 12 of docs/features/37: saving terrain data.
#include "Tests/GridTestsHelper.h"
#include "Core/TerrainCodec.h"

namespace
{
	FHeightMap Bumpy()
	{
		FHeightMap map(5, 4, 0.25f);
		map.SetCellSteps(2, 1, 7);
		map.SetCorner(0, 0, -300);
		return map;
	}
}

GRID_TEST(TerrainCodec, G26_G27_HeightsRoundTrip)
{
	const FHeightMap map = Bumpy();
	const std::vector<uint8> bytes = FTerrainCodec::Save(map);
	FHeightMap loaded;
	TestTrue(TEXT("Loads"), FTerrainCodec::Load(bytes, loaded));
	TestTrue(TEXT("Corners"), loaded.GetCorners() == map.GetCorners());
	TestEqual(TEXT("Step"), loaded.GetStepSize(), 0.25f);
	TestEqual(TEXT("Queries agree"), loaded.Sample(2.3f, 1.7f), map.Sample(2.3f, 1.7f));
	TestTrue(TEXT("Same bytes again"), FTerrainCodec::Save(loaded) == bytes);
	return true;
}

GRID_TEST(TerrainCodec, G27_DamagedDataIsRefused)
{
	const std::vector<uint8> bytes = FTerrainCodec::Save(Bumpy());
	FHeightMap out(1, 1);
	std::vector<uint8> bad = bytes;
	bad[10] ^= 1;
	TestFalse(TEXT("Flipped bit"), FTerrainCodec::Load(bad, out));
	bad = bytes;
	bad.pop_back();
	TestFalse(TEXT("Cut off"), FTerrainCodec::Load(bad, out));
	TestFalse(TEXT("Empty"), FTerrainCodec::Load({}, out));
	FLandscape land{FHeightMap(2, 2)};
	TestFalse(TEXT("Another kind of save"), FTerrainCodec::Load(bytes, land));
	TestEqual(TEXT("Target untouched"), static_cast<int32>(out.GetWidth()), 1);
	return true;
}

GRID_TEST(TerrainCodec, C90_LandscapeRoundTrip)
{
	FLandscape land(Bumpy());
	land.SetCombine(ELandformCombine::Strongest);
	FLandform hill;
	hill.id = 1;
	hill.x = 2;
	hill.y = 2;
	hill.radiusX = 2;
	hill.radiusY = 2;
	hill.height = 5;
	land.Add(hill);
	hill.id = 2;
	hill.x = 3;
	land.Add(hill);
	hill.id = 3;
	hill.shape = ELandformShape::Polygon;
	hill.points = {{-2, -2}, {2, -2}, {0, 2}};
	land.Add(hill);
	land.Merge({1, 2}, 4);
	FLandscape loaded{FHeightMap(1, 1)};
	TestTrue(TEXT("Loads"), FTerrainCodec::Load(FTerrainCodec::Save(land), loaded));
	TestEqual(TEXT("Forms"), loaded.GetLandforms().size(), size_t{2});
	TestTrue(TEXT("Rule"), loaded.GetCombine() == ELandformCombine::Strongest);
	TestTrue(TEXT("Same ground"), loaded.Compose().GetCorners() == land.Compose().GetCorners());
	TestTrue(TEXT("Still editable"), loaded.MoveTo(3, 1, 1));
	return true;
}

GRID_TEST(TerrainCodec, C90_HistoryRoundTrip)
{
	FHeightMap map(4, 4);
	FTerrainHistory history;
	FTerrainEditSession session(map);
	session.Raise({{1, 1}}, 2);
	session.Commit(map, &history);
	session.Raise({{2, 2}}, 1);
	session.Commit(map, &history);
	history.Undo(map);
	FTerrainHistory loaded;
	TestTrue(TEXT("Loads"), FTerrainCodec::Load(FTerrainCodec::Save(history), loaded));
	TestTrue(TEXT("Redo works"), loaded.Redo(map));
	TestTrue(TEXT("Both undos"), loaded.Undo(map) && loaded.Undo(map));
	TestEqual(TEXT("Flat again"), map.GetCellHeight(1, 1), 0.0f);
	return true;
}
