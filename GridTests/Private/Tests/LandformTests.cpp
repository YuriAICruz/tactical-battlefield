// Phase 9 of docs/features/37: hills, valleys, ridges and cliffs.
#include "Tests/GridTestsHelper.h"
#include "Core/Landforms.h"
#include "Core/TerrainEdit.h"

namespace
{
	FLandform Hill(int32 id, float x, float y, float radius = 3.0f, float height = 6.0f)
	{
		FLandform form;
		form.id = id;
		form.x = x;
		form.y = y;
		form.radiusX = radius;
		form.radiusY = radius;
		form.height = height;
		return form;
	}

	int32 At(const FLandscape& land, int32 x, int32 y)
	{
		return land.Compose().GetCorner(x, y);
	}
}

GRID_TEST(Landform, C46_C48_C49_C52_HillProfile)
{
	FLandscape land{FHeightMap(10, 10)};
	TestTrue(TEXT("Add"), land.Add(Hill(1, 4, 4)));
	TestEqual(TEXT("Peak"), At(land, 4, 4), 6);
	TestEqual(TEXT("One out"), At(land, 5, 4), 4);
	TestEqual(TEXT("Two out"), At(land, 4, 6), 2);
	TestEqual(TEXT("Foot"), At(land, 7, 4), 0);
	TestEqual(TEXT("Even all round"), At(land, 3, 4), At(land, 4, 5));
	TestFalse(TEXT("Used id"), land.Add(Hill(1, 1, 1)));
	TestFalse(TEXT("No radius"), land.Add(Hill(2, 1, 1, 0.0f)));
	return true;
}

GRID_TEST(Landform, C47_Shapes)
{
	FLandscape land{FHeightMap(12, 12)};
	FLandform oval = Hill(1, 6, 6);
	oval.radiusX = 4.0f;
	oval.radiusY = 2.0f;
	land.Add(oval);
	TestTrue(TEXT("Wider than deep"), At(land, 9, 6) > 0 && At(land, 6, 9) == 0);
	oval.shape = ELandformShape::Rectangle;
	TestTrue(TEXT("Rectangle"), land.Update(oval));
	TestEqual(TEXT("Sides level"), At(land, 8, 6), At(land, 8, 7));
	FLandform custom = Hill(1, 6, 6);
	custom.shape = ELandformShape::Polygon;
	custom.points = {{-4, -4}, {4, -4}, {-4, 4}};
	custom.peakX = -2;
	custom.peakY = -2;
	TestTrue(TEXT("Triangle"), land.Update(custom));
	TestTrue(TEXT("Inside it"), At(land, 3, 4) > 0);
	TestEqual(TEXT("Past the long side"), At(land, 8, 8), 0);
	custom.points.resize(2);
	TestFalse(TEXT("Not an outline"), land.Update(custom));
	return true;
}

GRID_TEST(Landform, C50_C51_C64_SlopePeakAndCliffs)
{
	FLandscape land{FHeightMap(10, 10)};
	FLandform hill = Hill(1, 4, 4, 4.0f, 8.0f);
	hill.plateau = 0.5f;
	land.Add(hill);
	TestEqual(TEXT("Flat top"), At(land, 6, 4), 8);
	TestEqual(TEXT("Then steep"), At(land, 7, 4), 4);
	hill.plateau = 0.0f;
	hill.peakX = 2.0f;
	land.Update(hill);
	TestEqual(TEXT("Peak moved"), At(land, 6, 4), 8);
	TestTrue(TEXT("Steeper on the near side"), At(land, 7, 4) < At(land, 5, 4));
	hill.peakX = 0.0f;
	hill.profile = ELandformProfile::Cliff;
	land.Update(hill);
	TestEqual(TEXT("Full to the brink"), At(land, 7, 4), 8);
	TestEqual(TEXT("Straight down"), At(land, 8, 4), 0);
	hill.profile = ELandformProfile::Dome;
	land.Update(hill);
	TestTrue(TEXT("Dome above cone"), At(land, 6, 4) > 4);
	hill.peakX = 9.0f;
	TestFalse(TEXT("Peak outside"), land.Update(hill));
	return true;
}

GRID_TEST(Landform, C53_C54_C58_OverlapAndRemoval)
{
	FHeightMap base(10, 10);
	base.SetCorner(9, 9, 2);
	FLandscape land(base);
	land.Add(Hill(1, 3, 4));
	land.Add(Hill(2, 5, 4, 3.0f, 3.0f));
	TestEqual(TEXT("Added up"), At(land, 3, 4), 7);
	land.SetCombine(ELandformCombine::Strongest);
	TestEqual(TEXT("Taller wins"), At(land, 3, 4), 6);
	land.SetCombine(ELandformCombine::Latest);
	TestEqual(TEXT("Newer wins"), At(land, 3, 4), 1);
	TestEqual(TEXT("Base elsewhere"), At(land, 9, 9), 2);
	TestTrue(TEXT("Remove"), land.Remove(2) && land.Remove(1));
	TestTrue(TEXT("Exactly the old ground"), land.Compose().GetCorners() == base.GetCorners());
	TestFalse(TEXT("Gone"), land.Remove(1));
	return true;
}

GRID_TEST(Landform, C55_C56_C57_ModifyMoveRotate)
{
	FLandscape land{FHeightMap(12, 12)};
	FLandform hill = Hill(1, 6, 6);
	hill.radiusX = 4.0f;
	hill.radiusY = 2.0f;
	land.Add(hill);
	const std::vector<int16> wide = land.Compose().GetCorners();
	TestTrue(TEXT("Turn"), land.Rotate(1, 90.0f));
	TestTrue(TEXT("Now tall"), At(land, 6, 9) > 0 && At(land, 9, 6) == 0);
	land.Rotate(1, 0.0f);
	TestTrue(TEXT("And back"), land.Compose().GetCorners() == wide);
	TestTrue(TEXT("Move"), land.MoveTo(1, 4, 4));
	TestEqual(TEXT("Same top"), At(land, 4, 4), 6);
	TestEqual(TEXT("Old place flat"), At(land, 9, 9), 0);
	FLandform current = *land.Find(1);
	current.height = 2.0f;
	TestTrue(TEXT("Lower it"), land.Update(current));
	TestEqual(TEXT("New height where it was moved to"), At(land, 4, 4), 2);
	TestFalse(TEXT("Unknown"), land.MoveTo(9, 1, 1));
	return true;
}

GRID_TEST(Landform, C59_Merge)
{
	FLandscape land{FHeightMap(12, 12)};
	land.Add(Hill(1, 4, 6));
	land.Add(Hill(2, 8, 6));
	const std::vector<int16> before = land.Compose().GetCorners();
	TestFalse(TEXT("One is no merge"), land.Merge({1}, 3));
	TestTrue(TEXT("Merge"), land.Merge({1, 2}, 3));
	TestEqual(TEXT("One landform"), land.GetLandforms().size(), size_t{1});
	TestTrue(TEXT("Same ground"), land.Compose().GetCorners() == before);
	const FLandform* merged = land.Find(3);
	TestTrue(TEXT("Moves as one"), land.MoveTo(3, merged->x, merged->y + 1));
	TestEqual(TEXT("Both moved"), At(land, 4, 7) + At(land, 8, 7), 12);
	return true;
}

GRID_TEST(Landform, C59_MergeKeepsTheGroundUnderEveryRule)
{
	for (const ELandformCombine rule : {ELandformCombine::Strongest, ELandformCombine::Latest})
	{
		FLandscape land{FHeightMap(12, 12)};
		land.SetCombine(rule);
		land.Add(Hill(1, 4, 6));
		land.Add(Hill(2, 6, 6, 3.0f, 3.0f));
		const std::vector<int16> before = land.Compose().GetCorners();
		TestTrue(TEXT("Merge"), land.Merge({1, 2}, 1));
		TestTrue(TEXT("Same ground"), land.Compose().GetCorners() == before);
	}
	FLandscape layered{FHeightMap(12, 12)};
	layered.SetCombine(ELandformCombine::Latest);
	layered.Add(Hill(1, 4, 6));
	layered.Add(Hill(2, 5, 6));
	layered.Add(Hill(3, 6, 6));
	TestFalse(TEXT("One lies between"), layered.Merge({1, 3}, 4));
	TestTrue(TEXT("Neighbours are fine"), layered.Merge({2, 3}, 4));
	return true;
}

GRID_TEST(Landform, C55_EditTheCurrentRecord)
{
	FLandscape land{FHeightMap(12, 12)};
	land.Add(Hill(1, 6, 6));
	land.MoveTo(1, 4, 4);
	FLandform current = *land.Find(1);
	current.height = 2.0f;
	TestTrue(TEXT("Lower it"), land.Update(current));
	TestEqual(TEXT("Stays where it was moved"), At(land, 4, 4), 2);
	return true;
}

GRID_TEST(Landform, C57_StampsTurnByQuarters)
{
	FLandscape land{FHeightMap(12, 12)};
	land.Add(Hill(1, 4, 6));
	land.Add(Hill(2, 7, 6));
	land.Merge({1, 2}, 3);
	TestFalse(TEXT("Odd angle"), land.Rotate(3, 30.0f));
	TestTrue(TEXT("Quarter turn"), land.Rotate(3, 90.0f));
	TestTrue(TEXT("Still raised"), At(land, static_cast<int32>(land.Find(3)->x), static_cast<int32>(land.Find(3)->y))
		!= 0);
	return true;
}

GRID_TEST(Landform, C54_HeightsSaturate)
{
	FHeightMap base(6, 6);
	base.SetCorner(3, 3, 32000);
	FLandscape land(base);
	land.Add(Hill(1, 3, 3, 2.0f, 5000.0f));
	TestEqual(TEXT("Stops at the limit"), At(land, 3, 3), 32767);
	FLandform broken = Hill(2, 1, 1);
	broken.shape = ELandformShape::Ridge;
	TestEqual(TEXT("A line needs points"), FLandscape::Evaluate(broken, 1, 1), 0.0f);
	return true;
}

GRID_TEST(Landform, C60_Split)
{
	FLandscape land{FHeightMap(10, 10)};
	land.Add(Hill(1, 4, 4));
	const std::vector<int16> before = land.Compose().GetCorners();
	std::vector<FGrid::FGridCoordinate> east;
	for (int32 y = 0; y < 10; ++y)
	{
		for (int32 x = 5; x < 10; ++x)
		{
			east.push_back({x, y});
		}
	}
	TestTrue(TEXT("Split"), land.Split(1, east, 2));
	TestTrue(TEXT("Same ground"), land.Compose().GetCorners() == before);
	FLandform part = *land.Find(2);
	part.height *= 0.5f;
	TestTrue(TEXT("Edit one part"), land.Update(part));
	TestEqual(TEXT("East lowered"), At(land, 5, 4), 2);
	TestEqual(TEXT("West kept"), At(land, 3, 4), 4);
	TestFalse(TEXT("Nothing to take"), land.Split(1, {{9, 9}}, 7));
	TestFalse(TEXT("Used id"), land.Split(1, east, 2));
	return true;
}

GRID_TEST(Landform, C61_C62_C63_ValleyBasinRidge)
{
	FHeightMap base(12, 12);
	FLandscape land(base);
	FLandform basin = Hill(1, 6, 6, 4.0f, -4.0f);
	basin.plateau = 0.5f;
	TestTrue(TEXT("Basin"), land.Add(basin));
	TestEqual(TEXT("Flat floor"), At(land, 7, 6), -4);
	TestEqual(TEXT("Enclosed"), At(land, 10, 6), 0);
	land.Remove(1);
	FLandform valley;
	valley.id = 2;
	valley.shape = ELandformShape::Ridge;
	valley.points = {{0, 6}, {12, 6}};
	valley.radiusX = 3.0f;
	valley.height = -3.0f;
	TestTrue(TEXT("Valley"), land.Add(valley));
	TestEqual(TEXT("Along the line"), At(land, 0, 6), At(land, 12, 6));
	TestEqual(TEXT("Deepest on the line"), At(land, 5, 6), -3);
	TestEqual(TEXT("Sides rise"), At(land, 5, 8), -1);
	valley.height = 3.0f;
	land.Update(valley);
	TestEqual(TEXT("Ridge"), At(land, 5, 6), 3);
	land.Rotate(2, 90.0f);
	TestTrue(TEXT("Turned about its position"), At(land, 0, 0) == 0);
	return true;
}

GRID_TEST(Landform, C65_C66_TransitionsStayLocal)
{
	FHeightMap base(12, 12);
	FLandscape land(base);
	FLandform hill = Hill(1, 4, 4);
	hill.profile = ELandformProfile::Cliff;
	land.Add(hill);
	const FHeightMap composed = land.Compose();
	for (int32 i = 0; i <= 12; ++i)
	{
		TestEqual(TEXT("Far side untouched"), static_cast<int32>(composed.GetCorner(12, i)), 0);
	}
	FTerrainEditSession session(composed);
	TestTrue(TEXT("Soften by hand"), session.Smooth({{6, 4}, {7, 4}}, ESmoothing::Average));
	TestTrue(TEXT("Inner side of the edge lowered"), session.GetPreview().GetCorner(6, 4) < composed.GetCorner(6, 4));
	TestTrue(TEXT("Outer side of the edge raised"), session.GetPreview().GetCorner(7, 4) > composed.GetCorner(7, 4));
	return true;
}
