#pragma once
#include "Core/GridEntity.h"
#include "Core/MovementSystem.h"
#include "Framework/AutomationShim.h"

#define MOVE_TEST(Group, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(F##Group##Name##Test, "Movement." #Group "." #Name, \
	                                 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool F##Group##Name##Test::RunTest(const FString& Parameters)

// A 5x5 open grid and a system on it.
struct FWorld
{
	FGrid grid{5, 5};
	FMovementSystem moves{grid};
	std::vector<FMovementEvent> events;

	FWorld()
	{
		moves.Subscribe([this](const FMovementEvent& event) { events.push_back(event); });
	}

	bool Add(FThingId id, int32 x, int32 y, double duration = 0.0, bool eightWay = false)
	{
		FActorDef def;
		def.id = id;
		def.cell = FCell(x, y);
		def.walkDuration = duration;
		def.eightWayFacing = eightWay;
		return moves.AddActor(def);
	}

	bool At(FThingId id, int32 x, int32 y) const
	{
		FCell cell;
		const FGrid::FTileData* tile = grid.TryGetTile(x, y);
		return moves.GetCell(id, cell) && cell == FCell(x, y) && tile != nullptr && tile->unit != nullptr;
	}

	EDirection Facing(FThingId id) const
	{
		EDirection facing = EDirection::UpLeft;
		moves.GetFacing(id, facing);
		return facing;
	}

	bool Heard(EMovementEvent type, FThingId actor, FCell from, FCell to) const
	{
		return std::any_of(events.begin(), events.end(), [&](const FMovementEvent& e)
		{
			return e.type == type && e.actor == actor && e.from == from && e.to == to;
		});
	}

	int Count(EMovementEvent type) const
	{
		return static_cast<int>(std::count_if(events.begin(), events.end(),
		                                      [type](const FMovementEvent& e) { return e.type == type; }));
	}
};
