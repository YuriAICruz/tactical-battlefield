// Phase 7 of docs/features/37: reservations, simultaneous moves, transactions and threads.
#include "Tests/SpatialTestsHelper.h"
#include "Spatial/SharedBattlefield.h"
#include <atomic>
#include <thread>

namespace
{
	bool Has(const std::vector<FMoveConflict>& conflicts, EMoveConflict reason)
	{
		return std::ranges::any_of(conflicts, [&](const FMoveConflict& c) { return c.reason == reason; });
	}
}

SPATIAL_TEST(Movement, B51_ReservedCellsAreHeld)
{
	FBattlefield field = Field(6, 3);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 0, 2));
	TestTrue(TEXT("Region"), field.Reserve(1, {{0, 3, 0}, {0, 3, 1}}));
	TestEqual(TEXT("Holder"), field.GetReservation({0, 3, 1}), 1u);
	TestEqual(TEXT("Cells"), field.GetReservedCells(1).size(), size_t{2});
	TestFalse(TEXT("Another unit"), field.Reserve(2, {{0, 4, 0}, {0, 3, 1}}));
	TestEqual(TEXT("All or nothing"), field.GetReservation({0, 4, 0}), 0u);
	TestFalse(TEXT("No entry"), field.MoveUnit(2, {0, 3, 1}));
	TestFalse(TEXT("No newcomer"), field.RegisterUnit(Unit(3, 3, 0)));
	TestTrue(TEXT("The holder may"), field.MoveUnit(1, {0, 3, 0}));
	TestTrue(TEXT("Replaced"), field.Reserve(1, {{0, 5, 0}}));
	TestEqual(TEXT("Old one free"), field.GetReservation({0, 3, 1}), 0u);
	TestTrue(TEXT("Released"), field.Release(1));
	TestFalse(TEXT("Twice"), field.Release(1));
	TestFalse(TEXT("Unknown unit"), field.Reserve(9, {{0, 1, 1}}));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Movement, B51_ReservationsBlockObjectsAndFloor)
{
	FBattlefield field = Field(4, 2);
	field.RegisterUnit(Unit(1, 0, 0));
	field.Reserve(1, {{0, 2, 0}});
	FEnvironmentObject rock;
	rock.id = 1;
	rock.origin = {0, 2, 0};
	rock.blocksMove = true;
	TestFalse(TEXT("No rock there"), field.AddObject(rock));
	TestFalse(TEXT("Floor stays"), field.SetSurface({0, 2, 0}, false));
	field.RemoveUnit(1);
	TestEqual(TEXT("Gone with the unit"), field.GetReservation({0, 2, 0}), 0u);
	TestTrue(TEXT("Now it fits"), field.AddObject(rock));
	return true;
}

SPATIAL_TEST(Movement, B52_UnitsMoveTogether)
{
	FBattlefield field = Field(5, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 1, 0));
	field.Reserve(2, {{0, 2, 0}});
	TestTrue(TEXT("A column advances"), field.ApplyMoves({{1, {0, 1, 0}}, {2, {0, 2, 0}}}));
	TestEqual(TEXT("Leader"), field.GetUnitAt({0, 2, 0}), 2u);
	TestEqual(TEXT("Follower"), field.GetUnitAt({0, 1, 0}), 1u);
	TestEqual(TEXT("Start freed"), field.GetUnitAt({0, 0, 0}), 0u);
	TestEqual(TEXT("Reservation used up"), field.GetReservation({0, 2, 0}), 0u);
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Movement, B53_ConflictsAreNamed)
{
	FBattlefield field = Field(5, 5);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 1, 0));
	field.RegisterUnit(Unit(3, 4, 4));
	TestTrue(TEXT("Swap"), Has(field.CheckMoves({{1, {0, 1, 0}}, {2, {0, 0, 0}}}), EMoveConflict::Crossing));
	TestTrue(TEXT("Crossed diagonals"),
	         Has(field.CheckMoves({{1, {0, 1, 1}}, {2, {0, 0, 1}}}), EMoveConflict::Crossing));
	TestTrue(TEXT("Same target"),
	         Has(field.CheckMoves({{1, {0, 2, 2}}, {2, {0, 2, 2}}}), EMoveConflict::SharedDestination));
	TestTrue(TEXT("Standing unit"), Has(field.CheckMoves({{1, {0, 4, 4}}}), EMoveConflict::Occupied));
	TestTrue(TEXT("Outside"), Has(field.CheckMoves({{1, {0, 9, 9}}}), EMoveConflict::Blocked));
	TestTrue(TEXT("Unknown"), Has(field.CheckMoves({{9, {0, 1, 1}}}), EMoveConflict::UnknownUnit));
	TestTrue(TEXT("Twice"), Has(field.CheckMoves({{1, {0, 2, 2}}, {1, {0, 3, 3}}}), EMoveConflict::DuplicateUnit));
	field.Reserve(3, {{0, 2, 2}});
	TestTrue(TEXT("Reserved"), Has(field.CheckMoves({{1, {0, 2, 2}}}), EMoveConflict::Reserved));
	TestTrue(TEXT("Fine"), field.CheckMoves({{1, {0, 0, 1}}}).empty());
	TestEqual(TEXT("Checking moves nobody"), field.GetUnitAt({0, 0, 0}), 1u);
	return true;
}

SPATIAL_TEST(Movement, B54_FailedMovesLeaveEverythingInPlace)
{
	FBattlefield field = Field(5, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 2, 0));
	field.Reserve(1, {{0, 1, 0}});
	std::vector<FMoveConflict> conflicts;
	TestFalse(TEXT("Second order fails"), field.ApplyMoves({{1, {0, 1, 0}}, {2, {0, 9, 0}}}, &conflicts));
	TestEqual(TEXT("Told why"), conflicts.size(), size_t{1});
	TestEqual(TEXT("First stayed"), field.GetUnit(1)->origin.x, 0);
	TestEqual(TEXT("Still on the map"), field.GetUnitAt({0, 2, 0}), 2u);
	TestEqual(TEXT("Reservation kept"), field.GetReservation({0, 1, 0}), 1u);
	TestTrue(TEXT("Cancel"), field.Release(1));
	TestTrue(TEXT("Others can pass"), field.MoveUnit(2, {0, 1, 0}));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Movement, B56_TransactionsAreAllOrNothing)
{
	FBattlefield field = Field(4, 4);
	field.RegisterUnit(Unit(1, 0, 0));
	std::vector<EBattlefieldChange> seen;
	field.Subscribe([&](const FBattlefieldChange& change) { seen.push_back(change.type); });

	TestFalse(TEXT("Fails"), field.Transact([](FBattlefield& f)
	{
		f.MoveUnit(1, {0, 1, 1});
		f.RegisterUnit(Unit(2, 2, 2));
		f.MarkInitialState();
		return false;
	}));
	TestEqual(TEXT("Back"), field.GetUnitAt({0, 0, 0}), 1u);
	TestTrue(TEXT("No newcomer"), field.GetUnit(2) == nullptr);
	TestTrue(TEXT("Silent"), seen.empty());

	bool thrown = false;
	try
	{
		field.Transact([](FBattlefield& f) -> bool
		{
			f.RemoveUnit(1);
			throw std::runtime_error("boom");
		});
	}
	catch (const std::runtime_error&)
	{
		thrown = true;
	}
	TestTrue(TEXT("Rethrown"), thrown);
	TestTrue(TEXT("Restored"), field.GetUnit(1) != nullptr);

	TestTrue(TEXT("Succeeds"), field.Transact([](FBattlefield& f)
	{
		f.RegisterUnit(Unit(2, 2, 2));
		f.Transact([](FBattlefield& inner)
		{
			inner.RegisterUnit(Unit(3, 3, 3));
			return false;
		});
		return f.MoveUnit(1, {0, 1, 1});
	}));
	TestTrue(TEXT("Inner undone alone"), field.GetUnit(2) != nullptr && field.GetUnit(3) == nullptr);
	TestEqual(TEXT("Two notices, after"), seen.size(), size_t{2});
	field.Reset();
	TestEqual(TEXT("Initial state untouched"), field.GetUnitIds().size(), size_t{0});
	TestFalse(TEXT("Nothing to run"), field.Transact(nullptr));
	return true;
}

SPATIAL_TEST(Movement, B53_RefusedMoverStillOccupies)
{
	FBattlefield field = Field(5, 1);
	field.RegisterUnit(Unit(1, 0, 0));
	field.RegisterUnit(Unit(2, 2, 0));
	const std::vector<FMoveConflict> conflicts = field.CheckMoves({{1, {0, 9, 0}}, {2, {0, 0, 0}}});
	TestEqual(TEXT("Both named"), conflicts.size(), size_t{2});
	TestTrue(TEXT("Its cell is taken"), Has(conflicts, EMoveConflict::Occupied));
	TestTrue(TEXT("Consistent"), Consistent(field));
	return true;
}

SPATIAL_TEST(Movement, B56_OuterFailureUndoesInnerSuccess)
{
	FBattlefield field = Field(4, 4);
	TestFalse(TEXT("Outer fails"), field.Transact([](FBattlefield& f)
	{
		f.Transact([](FBattlefield& inner) { return inner.RegisterUnit(Unit(1, 0, 0)); });
		return false;
	}));
	TestTrue(TEXT("Gone"), field.GetUnit(1) == nullptr);
	return true;
}

SPATIAL_TEST(Movement, B57_ThreadWritesSucceed)
{
	FSharedBattlefield shared(Field(16, 16));
	std::atomic<int32> failed{0};
	std::vector<std::thread> threads;
	for (int32 t = 0; t < 4; ++t)
	{
		threads.emplace_back([&shared, &failed, t]
		{
			for (int32 i = 0; i < 16; ++i)
			{
				const uint32 id = static_cast<uint32>(t * 1000 + i + 1);
				failed += shared.Write([&](FBattlefield& f) { return f.RegisterUnit(Unit(id, t * 4, i)); }) ? 0 : 1;
				failed += shared.Write([&](FBattlefield& f) { return f.MoveUnit(id, {0, t * 4 + 1, i}); }) ? 0 : 1;
			}
		});
	}
	for (std::thread& thread : threads)
	{
		thread.join();
	}
	TestEqual(TEXT("Every write worked"), failed.load(), 0);
	TestEqual(TEXT("All there"), shared.Snapshot().GetUnitIds().size(), size_t{64});
	return true;
}

SPATIAL_TEST(Movement, B57_ManyThreadsStayConsistent)
{
	FSharedBattlefield shared(Field(16, 16));
	std::atomic<int32> broken{0};
	std::vector<std::thread> threads;
	for (int32 t = 0; t < 4; ++t)
	{
		threads.emplace_back([&shared, t]
		{
			for (int32 i = 0; i < 50; ++i)
			{
				const uint32 id = static_cast<uint32>(t * 1000 + i + 1);
				shared.Write([&](FBattlefield& f) { return f.RegisterUnit(Unit(id, t * 4, i % 16)); });
				shared.Write([&](FBattlefield& f) { return f.MoveUnit(id, {0, t * 4 + 1, i % 16}); });
				shared.Write([&](FBattlefield& f) { return f.RemoveUnit(id); });
			}
		});
	}
	threads.emplace_back([&shared, &broken]
	{
		for (int32 i = 0; i < 100; ++i)
		{
			const bool ok = shared.Read([](const FBattlefield& f)
			{
				std::vector<std::string> problems;
				return f.Validate(problems);
			});
			broken += ok ? 0 : 1;
		}
	});
	for (std::thread& thread : threads)
	{
		thread.join();
	}
	TestEqual(TEXT("Never seen half done"), broken.load(), 0);
	TestEqual(TEXT("All removed"), shared.Snapshot().GetUnitIds().size(), size_t{0});
	return true;
}
