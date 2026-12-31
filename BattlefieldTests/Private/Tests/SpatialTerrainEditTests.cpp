// Phase 8 of docs/features/37: committing terrain edits to the battlefield.
#include "Tests/SpatialTestsHelper.h"

SPATIAL_TEST(TerrainEdit, C43_CommitReachesTheBattlefield)
{
	FBattlefield field = Field(5, 5);
	FTerrainEditSession session(*field.GetHeights());
	FTerrainHistory history;
	int32 notices = 0;
	field.Subscribe([&](const FBattlefieldChange& change)
	{
		notices += change.type == EBattlefieldChange::Height ? 1 : 0;
	});
	session.Raise({{2, 2}}, 3);
	TestEqual(TEXT("Preview only"), field.GetElevation({0, 2, 2}), 0.0f);
	TestTrue(TEXT("Commit"), field.CommitTerrain(0, session, &history));
	TestEqual(TEXT("Raised"), field.GetElevation({0, 2, 2}), 3.0f);
	TestEqual(TEXT("Told"), notices, 1);
	TestTrue(TEXT("Undo"), field.UndoTerrain(0, history));
	TestEqual(TEXT("Flat"), field.GetElevation({0, 2, 2}), 0.0f);
	TestTrue(TEXT("Redo"), field.RedoTerrain(0, history));
	TestEqual(TEXT("Raised again"), field.GetElevation({0, 2, 2}), 3.0f);
	TestFalse(TEXT("Bad layer"), field.CommitTerrain(5, session));
	TestFalse(TEXT("Bad layer undo"), field.UndoTerrain(5, history));
	return true;
}
