// Pushing one object (feature 39, tests 81-90, 99, 100, 107, 108, 114).
#include "Tests/MovementTestsHelper.h"

namespace
{
constexpr FThingId kCrate = 10;

bool Crate(FWorld& w, FThingId id, int32 x, int32 y, bool pushable = true, bool movable = true)
{
	FObjectDef def;
	def.id = id;
	def.cell = FCell(x, y);
	def.pushable = pushable;
	def.movable = movable;
	return w.moves.AddObject(def);
}

bool CrateAt(const FWorld& w, FThingId id, int32 x, int32 y)
{
	FCell cell;
	return w.moves.GetObjectCell(id, cell) && cell == FCell(x, y) && w.grid.IsBlocked(x, y);
}

// Every occupied cell and by which id.
std::vector<uint32> Occupancy(const FWorld& w)
{
	std::vector<uint32> ids;
	for (int32 y = 0; y < 5; ++y)
	{
		for (int32 x = 0; x < 5; ++x)
		{
			const FGrid::FTileData* tile = w.grid.TryGetTile(x, y);
			ids.push_back(tile->unit ? tile->unit->GetUnitId() : 0);
		}
	}
	return ids;
}

// The actor turns that way and uses the interact button, which pushes.
EInteractResult Push(FWorld& w, EDirection direction = EDirection::Right)
{
	w.moves.Face(1, direction);
	return w.moves.Interact(1).result;
}

// The push to the right from (0,0) is refused with `reason`, and nothing changes.
bool Refused(FWorld& w, EMoveResult reason)
{
	const std::vector<uint32> before = Occupancy(w);
	const bool result = Push(w) == EInteractResult::PushFailed;
	bool reported = false;
	for (const FMovementEvent& e : w.events)
	{
		reported |= e.type == EMovementEvent::PushFailed && e.actor == 1 && e.target == kCrate && e.result == reason;
	}
	return result && reported && Occupancy(w) == before && w.At(1, 0, 0) && CrateAt(w, kCrate, 1, 0) &&
		w.Count(EMovementEvent::ObjectPushed) == 0;
}
}

MOVE_TEST(Push, OneCellAndFollow) // 81, 82, 83, 100, 107
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, kCrate, 1, 0);
	TestEqual(TEXT("step"), Push(w), EInteractResult::Pushed);
	TestTrue(TEXT("crate on"), CrateAt(w, kCrate, 2, 0));
	TestTrue(TEXT("actor follows"), w.At(1, 1, 0));
	TestFalse(TEXT("old cell free"), w.grid.IsBlocked(0, 0));
	TestTrue(TEXT("event"), w.Heard(EMovementEvent::ObjectPushed, 1, {1, 0}, {2, 0}));
	return true;
}

MOVE_TEST(Push, NotIntoWallOrOutside) // 84, 85, 99, 108
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, kCrate, 1, 0);
	w.grid.SetTileWeight(2, 0, FGrid::kImpassableWeight);
	TestTrue(TEXT("wall"), Refused(w, EMoveResult::Blocked));

	FWorld edge;
	edge.Add(1, 3, 0);
	Crate(edge, kCrate, 4, 0);
	TestEqual(TEXT("edge"), Push(edge), EInteractResult::PushFailed);
	TestTrue(TEXT("unmoved"), edge.At(1, 3, 0) && CrateAt(edge, kCrate, 4, 0));
	return true;
}

MOVE_TEST(Push, NotIntoObjectOrActor) // 86, 87
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, kCrate, 1, 0);
	Crate(w, 11, 2, 0);
	TestTrue(TEXT("object, no chain by default"), Refused(w, EMoveResult::Blocked));

	FWorld a;
	a.Add(1, 0, 0);
	Crate(a, kCrate, 1, 0);
	a.Add(2, 2, 0);
	TestTrue(TEXT("actor"), Refused(a, EMoveResult::Blocked));
	return true;
}

MOVE_TEST(Push, Permissions) // 88, 89
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, kCrate, 1, 0, true, false);
	TestTrue(TEXT("immovable"), Refused(w, EMoveResult::Immovable));
	w.moves.SetObjectMovable(kCrate, true);
	TestEqual(TEXT("movable now"), Push(w), EInteractResult::Pushed);

	FWorld statue;
	statue.Add(1, 0, 0);
	Crate(statue, kCrate, 1, 0, false);
	TestEqual(TEXT("not a pushed thing"), statue.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestEqual(TEXT("nothing to push"), Push(statue), EInteractResult::NothingFound);
	TestEqual(TEXT("no push report"), statue.Count(EMovementEvent::PushFailed), 0); // nothing there to push
	TestTrue(TEXT("statue stays"), CrateAt(statue, kCrate, 1, 0));

	FWorld weak;
	FActorDef def;
	def.id = 1;
	def.canPush = false;
	TestTrue(TEXT("added"), weak.moves.AddActor(def));
	Crate(weak, kCrate, 1, 0);
	TestEqual(TEXT("actor cannot push"), weak.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestEqual(TEXT("nor with the button"), Push(weak), EInteractResult::NothingFound);
	return true;
}

MOVE_TEST(Push, OneCoordinatedOperation) // 90
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	Crate(w, kCrate, 1, 0);
	Push(w);
	w.moves.Advance(0.2);
	double ax = 0, ay = 0, cx = 0, cy = 0;
	w.moves.GetVisualPosition(1, ax, ay);
	w.moves.GetVisualPosition(kCrate, cx, cy);
	TestTrue(TEXT("side by side"), ax == 0.5 && cx == 1.5);
	TestEqual(TEXT("not landed yet"), w.Count(EMovementEvent::PushFinished), 0);
	w.moves.Advance(0.2);
	w.moves.GetVisualPosition(kCrate, cx, cy);
	TestTrue(TEXT("arrive together"), cx == 2.0 && !w.moves.IsMoving(1));
	TestTrue(TEXT("landed"), w.Heard(EMovementEvent::PushFinished, 1, {1, 0}, {2, 0}));
	return true;
}

MOVE_TEST(Push, ObjectOnAWallStays) // 99
{
	FWorld w;
	w.Add(1, 0, 0);
	Crate(w, kCrate, 1, 0);
	w.grid.SetTileWeight(1, 0, FGrid::kImpassableWeight);
	TestEqual(TEXT("blocked"), w.moves.RequestMove(1, EDirection::Right), EMoveResult::Blocked);
	TestTrue(TEXT("nothing moved"), w.At(1, 0, 0) && CrateAt(w, kCrate, 1, 0));
	return true;
}

MOVE_TEST(Push, ObjectRemovedMidPush) // 114
{
	FWorld w;
	w.Add(1, 0, 0, 0.4);
	Crate(w, kCrate, 1, 0);
	Push(w);
	TestTrue(TEXT("removed"), w.moves.RemoveObject(kCrate));
	TestFalse(TEXT("cell freed"), w.grid.IsBlocked(2, 0));
	FCell gone;
	TestFalse(TEXT("object gone"), w.moves.GetObjectCell(kCrate, gone));
	w.moves.Advance(1.0);
	TestTrue(TEXT("actor finishes"), w.At(1, 1, 0) && !w.moves.IsMoving(1));
	return true;
}
