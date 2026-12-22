// Phase 8 of docs/features/37: terrain editing.
#include "Tests/GridTestsHelper.h"
#include "Core/TerrainEdit.h"
#include <limits>

namespace
{
	using FCells = std::vector<FGrid::FGridCoordinate>;

	FCells Block(int32 x0, int32 y0, int32 x1, int32 y1)
	{
		FCells cells;
		for (int32 y = y0; y <= y1; ++y)
		{
			for (int32 x = x0; x <= x1; ++x)
			{
				cells.push_back({x, y});
			}
		}
		return cells;
	}
}

GRID_TEST(TerrainEdit, C32_C33_C37_C38_EditCells)
{
	FTerrainEditSession session{FHeightMap(6, 6)};
	TestTrue(TEXT("One cell"), session.SetCells({{2, 2}}, 3));
	TestEqual(TEXT("Height"), session.GetPreview().GetCellHeight(2, 2), 3.0f);
	TestTrue(TEXT("Raise"), session.Raise(Block(0, 0, 1, 1), 2));
	TestEqual(TEXT("Raised"), session.GetPreview().GetCellHeight(0, 0), 2.0f);
	TestTrue(TEXT("Lower"), session.Raise(Block(0, 0, 1, 1), -5));
	TestEqual(TEXT("Lowered"), session.GetPreview().GetCellHeight(0, 0), -3.0f);
	session.Raise({{5, 5}}, 100000);
	TestEqual(TEXT("Saturates"), static_cast<int32>(session.GetPreview().GetCorner(6, 6)), 32767);
	return true;
}

GRID_TEST(TerrainEdit, C34_C35_C36_BrushSizeAndStrength)
{
	FTerrainEditSession session{FHeightMap(9, 9)};
	FTerrainBrush brush;
	brush.steps = 4;
	brush.radius = 2;
	TestEqual(TEXT("Round"), session.BrushCells({4, 4}, brush).size(), size_t{21});
	brush.shape = EDistanceMetric::Chebyshev;
	TestEqual(TEXT("Square"), session.BrushCells({4, 4}, brush).size(), size_t{25});
	brush.shape = EDistanceMetric::Manhattan;
	TestEqual(TEXT("Diamond"), session.BrushCells({4, 4}, brush).size(), size_t{13});
	TestEqual(TEXT("Clipped"), session.BrushCells({0, 0}, brush).size(), size_t{6});
	brush.strength = 0.5f;
	TestTrue(TEXT("Stroke"), session.Brush({4, 4}, brush));
	TestEqual(TEXT("Half"), session.GetPreview().GetCellHeight(4, 4), 2.0f);
	session.Cancel();
	brush.strength = 1.0f;
	brush.falloff = true;
	session.Brush({4, 4}, brush);
	TestTrue(TEXT("Weaker at the rim"),
	         session.GetPreview().GetCellHeight(4, 4) > session.GetPreview().GetCellHeight(4, 2));
	brush.strength = 1.5f;
	TestFalse(TEXT("Too strong"), session.Brush({4, 4}, brush));
	brush.strength = std::numeric_limits<float>::quiet_NaN();
	TestFalse(TEXT("Not a number"), session.Brush({4, 4}, brush));
	brush.strength = 1.0f;
	TestFalse(TEXT("Centre outside"), session.Brush({20, 4}, brush));
	return true;
}

GRID_TEST(TerrainEdit, G10_C39_C66_FlattenKeepsTheOutside)
{
	FHeightMap map(6, 6);
	map.RaiseRegion(Block(0, 0, 5, 5), 4);
	FTerrainEditSession session(map);
	session.SetBoundary(EEditBoundary::Locked);
	TestTrue(TEXT("Flatten"), session.Flatten(Block(1, 1, 4, 4), 0));
	TestEqual(TEXT("Middle"), session.GetPreview().GetCellHeight(2, 2), 0.0f);
	for (int32 i = 0; i < 6; ++i)
	{
		TestEqual(TEXT("Outside kept"), session.GetPreview().GetCellHeight(i, 0), 4.0f);
		TestEqual(TEXT("Outside kept too"), session.GetPreview().GetCellHeight(5, i), 4.0f);
	}
	session.Cancel();
	session.SetBoundary(EEditBoundary::Shared);
	session.Flatten(Block(1, 1, 4, 4), 0, 0.5f);
	TestEqual(TEXT("Half way, to the edge of the selection"), session.GetPreview().GetCellHeight(1, 1), 2.0f);
	TestTrue(TEXT("Neighbours tilt"), session.GetPreview().GetCellHeight(0, 1) < 4.0f);
	return true;
}

GRID_TEST(TerrainEdit, G9_C40_SmoothingMethods)
{
	FHeightMap spike(4, 4);
	spike.SetCorner(2, 2, 9);
	for (const ESmoothing method : {ESmoothing::Average, ESmoothing::Weighted, ESmoothing::Median})
	{
		FTerrainEditSession session(spike);
		TestTrue(TEXT("Smooth"), session.Smooth(Block(0, 0, 3, 3), method));
		TestTrue(TEXT("Spike lowered"), session.GetPreview().GetCorner(2, 2) < 9);
	}
	FTerrainEditSession median(spike);
	median.Smooth(Block(0, 0, 3, 3), ESmoothing::Median);
	TestTrue(TEXT("Median changes the ground"), median.IsDirty());
	TestEqual(TEXT("Median removes it"), static_cast<int32>(median.GetPreview().GetCorner(2, 2)), 0);
	FTerrainEditSession none(spike);
	none.Smooth(Block(0, 0, 3, 3), ESmoothing::Average, 0.0f);
	TestFalse(TEXT("No strength, no change"), none.IsDirty());
	TestFalse(TEXT("No passes"), none.Smooth(Block(0, 0, 3, 3), ESmoothing::Average, 1.0f, 0));
	return true;
}

GRID_TEST(TerrainEdit, G11_C41_LevelBetweenPoints)
{
	FTerrainEditSession session{FHeightMap(9, 9)};
	const FCells all = Block(0, 0, 8, 8);
	TestFalse(TEXT("One point"), session.Level(all, {{{0, 0}, 0}}));
	TestTrue(TEXT("Two points"), session.Level(all, {{{0, 4}, 0}, {{8, 4}, 16}}));
	const FHeightMap& preview = session.GetPreview();
	TestEqual(TEXT("Start"), preview.GetCellHeight(0, 4), 0.5f);
	TestEqual(TEXT("Middle"), preview.GetCellHeight(4, 4), 8.0f);
	TestEqual(TEXT("Same across the line"), preview.GetCellHeight(4, 0), 8.0f);
	TestTrue(TEXT("Three points turn a corner"),
	         session.Level(all, {{{0, 0}, 0}, {{8, 0}, 8}, {{8, 8}, 0}}, ELevelCurve::Smooth));
	TestTrue(TEXT("Peak at the turn"),
	         session.GetPreview().GetCellHeight(8, 0) > session.GetPreview().GetCellHeight(8, 7));
	return true;
}

GRID_TEST(TerrainEdit, C42_C43_C44_PreviewCommitCancel)
{
	FHeightMap map(4, 4);
	FTerrainEditSession session(map);
	session.Raise({{1, 1}}, 2);
	TestEqual(TEXT("Map untouched"), map.GetCellHeight(1, 1), 0.0f);
	TestEqual(TEXT("Four corners"), session.GetChanges().size(), size_t{4});
	TestEqual(TEXT("Nine cells feel it"), session.GetChangedCells().size(), size_t{9});
	session.Cancel();
	TestFalse(TEXT("Cancelled"), session.IsDirty());
	session.Raise({{1, 1}}, 2);
	TestTrue(TEXT("Commit"), session.Commit(map));
	TestEqual(TEXT("Applied"), map.GetCellHeight(1, 1), 2.0f);
	TestFalse(TEXT("Clean again"), session.IsDirty());
	map.SetCorner(0, 0, 7);
	session.Raise({{2, 2}}, 1);
	TestFalse(TEXT("Stale map refused"), session.Commit(map));
	return true;
}

GRID_TEST(TerrainEdit, C45_UndoAndRedo)
{
	FHeightMap map(4, 4);
	FTerrainHistory history;
	FTerrainEditSession session(map);
	session.Raise({{1, 1}}, 2);
	session.Commit(map, &history);
	const std::vector<int16> first = map.GetCorners();
	session.Raise({{2, 2}}, 3);
	session.Commit(map, &history);
	const std::vector<int16> second = map.GetCorners();
	TestTrue(TEXT("Undo"), history.Undo(map));
	TestTrue(TEXT("One back"), map.GetCorners() == first);
	TestTrue(TEXT("Redo"), history.Redo(map));
	TestTrue(TEXT("Forward"), map.GetCorners() == second);
	history.Undo(map);
	history.Undo(map);
	TestEqual(TEXT("Flat"), map.GetCellHeight(1, 1), 0.0f);
	TestFalse(TEXT("Nothing left"), history.Undo(map));
	map.SetCorner(1, 1, 5);
	TestFalse(TEXT("Changed behind its back"), history.Redo(map));
	history.Clear();
	TestFalse(TEXT("Cleared"), history.CanRedo() || history.CanUndo());
	return true;
}

GRID_TEST(TerrainEdit, C45_HistoryIsBounded)
{
	FHeightMap map(2, 2);
	FTerrainHistory history;
	FTerrainEditSession session(map);
	for (int32 i = 0; i < FTerrainHistory::kMaxSteps + 5; ++i)
	{
		session.Raise({{0, 0}}, 1);
		session.Commit(map, &history);
	}
	int32 undone = 0;
	while (history.Undo(map))
	{
		++undone;
	}
	TestEqual(TEXT("Only the last ones"), undone, FTerrainHistory::kMaxSteps);
	TestEqual(TEXT("Oldest kept state"), map.GetCellHeight(0, 0), 5.0f);
	return true;
}
