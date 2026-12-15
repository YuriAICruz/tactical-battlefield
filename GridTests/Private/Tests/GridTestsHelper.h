#pragma once
#include "Framework/AutomationShim.h"
#include "Core/Grid.h"
#include "Core/GridEntity.h"
#include "Platform/GridLog.h"

#include <algorithm>
#include <string>
#include <vector>

// One macro per test: GRID_TEST(Path, ExactBudget) { ... } registers "Hellmarch.Grid.Path.ExactBudget".
#define GRID_TEST(Suite, Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(F##Suite##Name, "Hellmarch.Grid." #Suite "." #Name, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool F##Suite##Name::RunTest(const FString& Parameters)

using Coord = FGrid::FGridCoordinate;

namespace GridTestsHelper
{
inline FGrid CreateGrid(int width = 10, int height = 10)
{
	return FGrid(static_cast<uint16_t>(width), static_cast<uint16_t>(height));
}

// Impassable column at x, with one open tile at gapY (no gap when gapY is outside the grid).
inline void MakeWall(FGrid& grid, int32 x, int32 gapY = -1)
{
	for (int32 y = 0; y < grid.GetHeight(); ++y)
	{
		if (y != gapY)
		{
			grid.SetTileWeight(x, y, FGrid::kImpassableWeight);
		}
	}
}

inline bool Contains(const std::vector<Coord>& tiles, const Coord& coord)
{
	return std::ranges::find(tiles, coord) != tiles.end();
}

inline bool HasDuplicates(const std::vector<Coord>& tiles)
{
	for (size_t i = 0; i < tiles.size(); ++i)
	{
		for (size_t j = i + 1; j < tiles.size(); ++j)
		{
			if (tiles[i] == tiles[j])
			{
				return true;
			}
		}
	}
	return false;
}

// Every step moves exactly one tile up, down, left or right (no diagonals, no jumps, no standing still).
inline bool IsContinuousPath(const std::vector<Coord>& path)
{
	for (size_t i = 1; i < path.size(); ++i)
	{
		if (std::abs(path[i].x - path[i - 1].x) + std::abs(path[i].y - path[i - 1].y) != 1)
		{
			return false;
		}
	}
	return true;
}

// The cost the weighted search charges for a path: 1 + weight for every tile entered (the start is free).
inline int32 PathCost(const FGrid& grid, const std::vector<Coord>& path)
{
	int32 cost = 0;
	for (size_t i = 1; i < path.size(); ++i)
	{
		cost += 1 + grid.TryGetTile(path[i])->weight;
	}
	return cost;
}

// An entity that is never allowed to move (CanMove is virtual on FGridEntity).
class FFrozenEntity : public FGridEntity
{
public:
	using FGridEntity::FGridEntity;

	bool CanMove(int32) const override
	{
		return false;
	}
};

inline FGridEntity MakeEntity(uint32 id, ETeams team)
{
	FGridEntity entity(id);
	entity.SetTeam(team);
	return entity;
}

// Captures FGridLog messages while alive, then puts the previous sink back (so --verbose keeps working).
class FLogCapture
{
public:
	FLogCapture() : mPrevious(FGridLog::GetSink())
	{
		Clear();
		FGridLog::SetSink(&Sink);
	}

	~FLogCapture()
	{
		FGridLog::SetSink(mPrevious);
	}

	FLogCapture(const FLogCapture&) = delete;
	FLogCapture& operator=(const FLogCapture&) = delete;

	static void Clear()
	{
		sCalls = 0;
		sVerbosity = ELogVerbosity::Log;
		sMessage.clear();
	}

	static void Sink(ELogVerbosity verbosity, const char* message)
	{
		++sCalls;
		sVerbosity = verbosity;
		sMessage = message;
	}

	static inline int sCalls = 0;
	static inline ELogVerbosity sVerbosity = ELogVerbosity::Log;
	static inline std::string sMessage;

private:
	FLogSink mPrevious;
};
}

using namespace GridTestsHelper;
