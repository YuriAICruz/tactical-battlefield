#include "Core/Grid.h"
#include "Core/GridEntity.h"
#include <algorithm>
#include <cassert>
#include <queue>

#include "Platform/GridLog.h"

#define GRID_LOG(Verbosity, ...) FGridLog::Write(ELogVerbosity::Verbosity, __VA_ARGS__)

static constexpr FGrid::FGridCoordinate kDirections[]
{
	{1, 0},
	{-1, 0},
	{0, 1},
	{0, -1}
};

FGrid::FGrid(uint16_t width, uint16_t height) :
	mWidth(width),
	mHeight(height)
{
	size_t tileCount = static_cast<size_t>(width) * static_cast<size_t>(height);

	mGCost.resize(tileCount);
	mDistance.resize(tileCount);
	mParents.resize(tileCount);
	mVisitedGeneration.resize(tileCount);
	mDiscoveredGeneration.resize(tileCount);
	mQueue.resize(tileCount);
	mActorPositions.reserve(tileCount);

	mTiles.reserve(static_cast<size_t>(width) * static_cast<size_t>(height));
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			mTiles.emplace_back(x, y);
		}
	}
}

uint16_t FGrid::GetWidth() const
{
	return mWidth;
}

uint16_t FGrid::GetHeight() const
{
	return mHeight;
}

bool FGrid::IsValid(int32 x, int32 y) const
{
	if (x < 0 || x >= mWidth)
		return false;

	if (y < 0 || y >= mHeight)
		return false;

	return true;
}

bool FGrid::IsValid(const FGridCoordinate& coord) const
{
	return IsValid(coord.x, coord.y);
}

bool FGrid::IsBlocked(int32 x, int32 y) const
{
	if (!IsValid(x, y))
	{
		return true;
	}

	const FTileData* tile = GetTile(x, y);
	return tile->IsBlocked();
}

bool FGrid::IsBlocked(const FGridCoordinate& coord) const
{
	return IsBlocked(coord.x, coord.y);
}

const FGrid::FTileData* FGrid::TryGetTile(int32 x, int32 y) const
{
	if (!IsValid(x, y))
		return nullptr;

	return &mTiles[GetIndex(x, y)];
}

const FGrid::FTileData* FGrid::TryGetTile(const FGridCoordinate& coord) const
{
	return TryGetTile(coord.x, coord.y);
}

FGrid::FTileData* FGrid::GetTile(int32 x, int32 y)
{
	assert(IsValid(x, y));
	return &mTiles[GetIndex(x, y)];
}

FGrid::FTileData* FGrid::GetTile(const FGridCoordinate& coord)
{
	return GetTile(coord.x, coord.y);
}

const FGrid::FTileData* FGrid::GetTile(int32 x, int32 y) const
{
	assert(IsValid(x, y));
	return &mTiles[GetIndex(x, y)];
}

const FGrid::FTileData* FGrid::GetTile(const FGridCoordinate& coord) const
{
	return GetTile(coord.x, coord.y);
}

size_t FGrid::TryGetIndex(int32 x, int32 y) const
{
	if (!IsValid(x, y))
	{
		return 0;
	}

	return GetIndex(x, y);
}

size_t FGrid::GetIndex(int32 x, int32 y) const
{
	assert(IsValid(x,y));
	return y * mWidth + x;
}

size_t FGrid::GetIndex(const FGridCoordinate& coord) const
{
	return GetIndex(coord.x, coord.y);
}

bool FGrid::IsVisited(uint32 Index) const
{
	return mVisitedGeneration[Index] == mCurrentGeneration;
}

void FGrid::AddGeneration() const
{
	//Reset if the generation overflow the uint32
	if (++mCurrentGeneration == 0)
	{
		std::ranges::fill(mVisitedGeneration, 0);
		std::ranges::fill(mDiscoveredGeneration, 0);
		mCurrentGeneration = 1;
	}
}

uint16 FGrid::Heuristic(const FGridCoordinate& A, const FGridCoordinate& B)
{
	return static_cast<uint16>(abs(A.x - B.x) + abs(A.y - B.y));
}

bool FGrid::IsDiscovered(uint32 index) const
{
	return mDiscoveredGeneration[index] == mCurrentGeneration;
}

template <typename TGoalPredicate, typename THeuristic>
bool FGrid::RunWeightedSearch(
	const FGridCoordinate& start,
	uint16 maxCost,
	TGoalPredicate&& goalPredicate,
	THeuristic&& heuristic,
	bool checkBlockedTiles,
	ETeams passThroughTeam) const
{
	AddGeneration();

	const uint32 startIndex = GetIndex(start);

	//mDiscoveredGeneration[startIndex] = mCurrentGeneration;
	mParents[startIndex] = -1;
	mGCost[startIndex] = 0;

	std::priority_queue<FPathNode, std::vector<FPathNode>, std::greater<FPathNode>> openSet;

	openSet.push({startIndex, heuristic(startIndex, 0)});

	while (!openSet.empty())
	{
		const FPathNode currentNode = openSet.top();
		openSet.pop();

		const uint32 currentIndex = currentNode.index;

		if (IsVisited(currentIndex))
		{
			continue;
		}

		mVisitedGeneration[currentIndex] = mCurrentGeneration;

		if (goalPredicate(currentIndex))
		{
			return true;
		}

		const FTileData& currentTile = mTiles[currentIndex];

		for (const FGridCoordinate& dir : kDirections)
		{
			FGridCoordinate neighbour{currentTile.coord.x + dir.x, currentTile.coord.y + dir.y};

			if (!IsValid(neighbour))
			{
				continue;
			}

			const uint32 neighbourIndex = GetIndex(neighbour);

			if (IsVisited(neighbourIndex))
			{
				continue;
			}

			const FTileData& neighbourTile = mTiles[neighbourIndex];

			if (checkBlockedTiles)
			{
				if (neighbourTile.IsWeightBlocked())
				{
					continue;
				}
				// Units block movement, except allies of passThroughTeam, which can be crossed (not stopped on).
				if (neighbourTile.unit != nullptr &&
					(passThroughTeam == ETeams::Null || neighbourTile.unit->GetTeam() != passThroughTeam))
				{
					continue;
				}
			}
			else
			{
				if (neighbourTile.IsWeightBlocked())
				{
					continue;
				}
			}

			const uint32 newCost = static_cast<uint32>(mGCost[currentIndex]) + 1u +
				static_cast<uint32>(neighbourTile.weight);

			if (newCost > maxCost)
			{
				continue;
			}

			const bool bFirstVisit = !IsDiscovered(neighbourIndex);

			if (bFirstVisit)
			{
				mDiscoveredGeneration[neighbourIndex] = mCurrentGeneration;
			}

			if (bFirstVisit || newCost < mGCost[neighbourIndex])
			{
				mGCost[neighbourIndex] = static_cast<uint16>(newCost);
				mParents[neighbourIndex] = static_cast<int32>(currentIndex);
				const uint32 priority = heuristic(neighbourIndex, newCost);
				openSet.push({neighbourIndex, static_cast<uint16>(priority)});
			}
		}
	}

	return false;
}

void FGrid::GetNeighbours(const FGridCoordinate& coord, std::vector<FGridCoordinate>& neighbours, uint16_t size,
                          bool bIncludeCenter) const
{
	neighbours.clear();
	neighbours.reserve(1 + 2 * size * (size + 1));

	if (!IsValid(coord))
	{
		return;
	}

	if (bIncludeCenter)
	{
		neighbours.push_back(coord);
	}

	if (size == 0)
	{
		return;
	}

	for (int y = -size; y <= size; ++y)
	{
		for (int x = -size; x <= size; ++x)
		{
			if (abs(x) + abs(y) > size)
			{
				continue;
			}
			if (x == 0 && y == 0)
			{
				continue;
			}

			FGridCoordinate neighbour
			{
				coord.x + x,
				coord.y + y
			};

			if (!IsValid(neighbour))
			{
				continue;
			}

			neighbours.push_back(neighbour);
		}
	}
}

void FGrid::GetWeightedNeighbours(const FGridCoordinate& coord, std::vector<FGridCoordinate>& neighbours,
                                  uint16 size, bool checkBlockedTiles, ETeams passThroughTeam) const
{
	neighbours.clear();

	if (!IsValid(coord))
	{
		return;
	}

	const uint32 startIndex = GetIndex(coord);
	RunWeightedSearch(
		coord,
		size,
		[&](uint32 currentIndex)
		{
			// A tile crossed through an ally is not a valid place to stop.
			if (!checkBlockedTiles || currentIndex == startIndex || mTiles[currentIndex].unit == nullptr)
			{
				neighbours.push_back(mTiles[currentIndex].coord);
			}

			return false;
		},
		[&](uint32, uint32 gCost)
		{
			return gCost;
		},
		checkBlockedTiles,
		passThroughTeam);
}

int32 FGrid::GetDistance(FGridCoordinate origin, FGridCoordinate destination) const
{
	// Not Heuristic(): that one is uint16 for the search queue and wraps past 65535 (a 65535 x 3 grid reaches 65536).
	return std::abs(origin.x - destination.x) + std::abs(origin.y - destination.y);
}

int32 FGrid::GetWeightedDistance(FGridCoordinate start, FGridCoordinate destination, bool checkBlockedTiles,
                                 ETeams passThroughTeam) const
{
	if (!IsValid(start) || !IsValid(destination))
	{
		return -1;
	}

	if (start == destination)
	{
		return 0;
	}

	const uint32 destinationIndex = GetIndex(destination);
	if (checkBlockedTiles && passThroughTeam != ETeams::Null && mTiles[destinationIndex].unit != nullptr)
	{
		// Allies can be crossed but never stopped on.
		return -1;
	}

	const bool bFound =
		RunWeightedSearch(
			start,
			INT16_MAX,
			[&](uint32 currentIndex)
			{
				return currentIndex == destinationIndex;
			},
			[&](uint32, uint32 gCost)
			{
				return gCost;
			},
			checkBlockedTiles,
			passThroughTeam);

	if (!bFound)
	{
		return -1;
	}

	return mGCost[destinationIndex];
}

bool FGrid::HasLineOfSight(const FGridCoordinate& start, const FGridCoordinate& end, bool checkBlockedTiles) const
{
	if (!IsValid(start) || !IsValid(end))
	{
		return false;
	}

	int32 x0 = start.x;
	int32 y0 = start.y;
	int32 x1 = end.x;
	int32 y1 = end.y;

	const int32 dx = std::abs(x1 - x0);
	const int32 dy = std::abs(y1 - y0);

	const int32 sx = (x0 < x1) ? 1 : -1;
	const int32 sy = (y0 < y1) ? 1 : -1;

	int32 err = dx - dy;

	while (true)
	{
		const FGridCoordinate current{x0, y0};

		if (current != start && current != end)
		{
			if (const FTileData* tile = GetTile(current))
			{
				if (checkBlockedTiles)
				{
					if (tile->IsBlocked())
					{
						return false;
					}
				}
				else
				{
					if (tile->IsWeightBlocked())
					{
						return false;
					}
				}
			}
		}

		if (x0 == x1 && y0 == y1)
		{
			break;
		}

		const int32 e2 = err * 2;

		if (e2 > -dy)
		{
			err -= dy;
			x0 += sx;
		}

		if (e2 < dx)
		{
			err += dx;
			y0 += sy;
		}
	}

	return true;
}

void FGrid::GetVisibleTiles(const FGridCoordinate& origin, int32 range,
                            std::vector<FGridCoordinate>& visibleTiles, bool checkBlockedTiles) const
{
	visibleTiles.clear();

	for (int32 y = origin.y - range; y <= origin.y + range; ++y)
	{
		for (int32 x = origin.x - range; x <= origin.x + range; ++x)
		{
			FGridCoordinate target{x, y};

			if (!IsValid(target))
			{
				continue;
			}

			if (GetDistance(origin, target) > range)
			{
				continue;
			}

			if (HasLineOfSight(origin, target, checkBlockedTiles))
			{
				visibleTiles.push_back(target);
			}
		}
	}
}

bool FGrid::GetPath(const FGridCoordinate& start, const FGridCoordinate& end, uint16 size,
                    std::vector<FGridCoordinate>& path)
{
	path.clear();
	if (!IsValid(start))
	{
		return false;
	}
	if (!IsValid(end))
	{
		return false;
	}
	if (start == end)
	{
		path.push_back(start);
		return true;
	}

	AddGeneration();
	const uint32 startIndex = GetIndex(start);
	const uint32 endIndex = GetIndex(end);
	uint32 queueHead = 0;
	uint32 queueTail = 0;

	mQueue[queueTail++] = startIndex;

	mVisitedGeneration[startIndex] = mCurrentGeneration;
	mParents[startIndex] = -1;
	mDistance[startIndex] = 0;

	bool bFound = false;
	while (queueHead < queueTail)
	{
		const uint32 currentIndex = mQueue[queueHead++];
		if (currentIndex == endIndex)
		{
			bFound = true;
			break;
		}

		const uint16 currentDistance = mDistance[currentIndex];
		if (currentDistance >= size)
		{
			continue;
		}

		const FTileData& currentTile = mTiles[currentIndex];
		for (const FGridCoordinate& dir : kDirections)
		{
			FGridCoordinate neighbour
			{
				currentTile.coord.x + dir.x,
				currentTile.coord.y + dir.y
			};

			if (!IsValid(neighbour))
			{
				continue;
			}

			const uint32 neighbourIndex = GetIndex(neighbour);
			if (IsVisited(neighbourIndex))
			{
				continue;
			}

			const FTileData& neighbourTile = mTiles[neighbourIndex];
			if (neighbourTile.IsBlocked())
			{
				continue;
			}

			mVisitedGeneration[neighbourIndex] = mCurrentGeneration;
			mParents[neighbourIndex] = static_cast<int32>(currentIndex);
			mDistance[neighbourIndex] = currentDistance + 1;
			mQueue[queueTail++] = neighbourIndex;
		}
	}

	if (!bFound)
	{
		return false;
	}

	int32 current = static_cast<int32>(endIndex);
	while (current != -1)
	{
		path.push_back(mTiles[current].coord);
		current = mParents[current];
	}

	std::ranges::reverse(path);
	return true;
}

bool FGrid::GetWeightedPath(const FGridCoordinate& start, const FGridCoordinate& end,
                            std::vector<FGridCoordinate>& path,
                            uint16 size, bool checkBlockedTiles) const
{
	path.clear();

	if (!IsValid(start) || !IsValid(end))
	{
		return false;
	}

	if (start == end)
	{
		path.push_back(start);
		return true;
	}

	const uint32 endIndex = GetIndex(end);

	const bool bFound =
		RunWeightedSearch(
			start,
			size,
			[&](uint32 currentIndex)
			{
				return currentIndex == endIndex;
			},
			[&](uint32 index, uint32 gCost)
			{
				return gCost + Heuristic(mTiles[index].coord, end);
			},
			checkBlockedTiles);

	if (!bFound)
	{
		return false;
	}

	int32 current =
		static_cast<int32>(endIndex);

	while (current != -1)
	{
		path.push_back(mTiles[current].coord);
		current = mParents[current];
	}

	std::ranges::reverse(path);

	return true;
}

FGrid::FGridCoordinate FGrid::GetUnitPosition(const FGridEntity* actor) const
{
	if (actor == nullptr)
	{
		return {-1, -1};
	}

	auto it = mActorPositions.find(const_cast<FGridEntity*>(actor));
	if (it == mActorPositions.end())
	{
		GRID_LOG(Error, "FGrid/GetUnitPosition: unit not found team[%d]", static_cast<int>(actor->GetTeam()));
		return {-1, -1};
	}
	return it->second;
}

void FGrid::GetUnitsOnArea(
	const std::vector<FGridCoordinate>& area, std::vector<const FGridEntity*>& units, ETeams filterMask) const
{
	units.clear();
	units.reserve(area.size());
	for (auto coord : area)
	{
		const FTileData* tile = GetTile(coord);
		if (tile->unit)
		{
			if (HasFlag(filterMask, tile->unit->GetTeam()))
			{
				units.push_back(tile->unit);
			}
		}
	}
}

bool FGrid::MoveUnitToTile(const FGridCoordinate& coord, FGridEntity* actor)
{
	if (actor == nullptr || !actor->CanMove())
	{
		GRID_LOG(Error, "FGrid/MoveUnitToTile: invalid unit");
		return false;
	}

	if (!IsValid(coord))
	{
		GRID_LOG(Error, "FGrid/MoveUnitToTile: invalid coord (%d, %d)", coord.x, coord.y);
		return false;
	}

	FTileData* tile = GetTile(coord);

	if (tile->unit == actor)
	{
		return true;
	}

	if (tile->IsBlocked())
	{
		GRID_LOG(Error, "FGrid/MoveUnitToTile: invalid tile (%d, %d)", coord.x, coord.y);
		return false;
	}

	auto it = mActorPositions.find(const_cast<FGridEntity*>(actor));
	if (it != mActorPositions.end())
	{
		const FGridCoordinate& oldCoord = it->second;
		auto oldTile = GetTile(oldCoord);
		assert(oldTile->unit == actor);
		if (oldTile->unit != actor)
		{
			GRID_LOG(Error,
				"FGrid/MoveUnitToTile: no actor on old position (%d, %d)", oldCoord.x, oldCoord.y);
			return false;
		}
		oldTile->unit = nullptr;
	}

	tile->unit = actor;
	mActorPositions[actor] = coord;
	return true;
}

void FGrid::RemoveUnitFromTile(const FGridEntity* target)
{
	FGridCoordinate pos = GetUnitPosition(target);
	FTileData* tile = GetTile(pos);
	assert(tile->unit == target);
	if (tile->unit == target)
	{
		tile->unit = nullptr;
	}
}

void FGrid::ForgetUnit(const FGridEntity* target)
{
	const auto it = mActorPositions.find(const_cast<FGridEntity*>(target));
	if (it == mActorPositions.end())
	{
		return;
	}
	FTileData* tile = GetTile(it->second);
	if (tile != nullptr && tile->unit == target)
	{
		tile->unit = nullptr;
	}
	mActorPositions.erase(it);
}

void FGrid::ClearUnits()
{
	for (FTileData& tile : mTiles)
	{
		tile.unit = nullptr;
	}
	mActorPositions.clear();
}

bool FGrid::TryGetRecordedPosition(const FGridEntity* actor, FGridCoordinate& position) const
{
	auto it = mActorPositions.find(const_cast<FGridEntity*>(actor));
	if (it == mActorPositions.end())
	{
		return false;
	}
	position = it->second;
	return true;
}

bool FGrid::RestoreUnitPosition(FGridEntity* actor, const FGridCoordinate& coord, bool onTile)
{
	if (actor == nullptr || !IsValid(coord))
	{
		return false;
	}

	FTileData* target = GetTile(coord);
	if (onTile && target->unit != nullptr && target->unit != actor)
	{
		// Two units on one tile would leave one record pointing at a tile that belongs to the other.
		return false;
	}

	auto it = mActorPositions.find(actor);
	if (it != mActorPositions.end() && IsValid(it->second))
	{
		FTileData* oldTile = GetTile(it->second);
		if (oldTile->unit == actor)
		{
			oldTile->unit = nullptr;
		}
	}

	mActorPositions[actor] = coord;
	if (onTile)
	{
		target->unit = actor;
	}
	return true;
}

void FGrid::SetTileWeight(int32 x, int32 y, int8_t weight)
{
	if (!IsValid(x, y))
	{
		return;
	}

	GetTile(x, y)->weight = weight;
}

void FGrid::SetTileTag(int32 x, int32 y, int32 tag)
{
	if (!IsValid(x, y))
	{
		return;
	}

	GetTile(x, y)->tag = tag;
}

int32 FGrid::GetTileTag(int32 x, int32 y) const
{
	if (!IsValid(x, y))
	{
		return 0;
	}

	return GetTile(x, y)->tag;
}

void FGrid::SetTileBlocksSight(int32 x, int32 y, bool blocksSight)
{
	if (!IsValid(x, y))
	{
		return;
	}

	GetTile(x, y)->blocksSight = blocksSight;
}

bool FGrid::BlocksSight(int32 x, int32 y) const
{
	return IsValid(x, y) && GetTile(x, y)->blocksSight;
}

namespace
{
	// A fraction num / den with den > 0 (exact: the line of fire is worked out on integers only).
	struct FFraction
	{
		int64 num;
		int64 den;
	};

	bool Less(const FFraction& a, const FFraction& b)
	{
		return a.num * b.den < b.num * a.den;
	}

	// The open range of t (segment A + t * D) where the coordinate is strictly inside (low, low + 2).
	// Returns false when D == 0 and A is not inside (the segment never is).
	bool OpenSlab(int64 a, int64 d, int64 low, FFraction& from, FFraction& to)
	{
		if (d == 0)
		{
			from = {-1, 1};
			to = {2, 1};
			return a > low && a < low + 2;
		}
		if (d > 0)
		{
			from = {low - a, d};
			to = {low + 2 - a, d};
		}
		else
		{
			from = {a - (low + 2), -d};
			to = {a - low, -d};
		}
		return true;
	}

	// Does the segment A + t * D (0 <= t <= 1, doubled coordinates) enter the inside of tile (x, y)? `entry` is the t
	// where it does. Shared by HasLineOfFire and GetTilesOnLine so the two always agree.
	bool EntersTile(int64 ax, int64 ay, int64 dx, int64 dy, int32 x, int32 y, FFraction& entry)
	{
		FFraction xFrom, xTo, yFrom, yTo;
		if (!OpenSlab(ax, dx, 2 * static_cast<int64>(x), xFrom, xTo) ||
			!OpenSlab(ay, dy, 2 * static_cast<int64>(y), yFrom, yTo))
		{
			return false;
		}
		FFraction low{0, 1};
		FFraction high{1, 1};
		for (const FFraction& f : {xFrom, yFrom})
		{
			if (Less(low, f))
			{
				low = f;
			}
		}
		for (const FFraction& f : {xTo, yTo})
		{
			if (Less(f, high))
			{
				high = f;
			}
		}
		entry = low;
		return Less(low, high);
	}
}

bool FGrid::HasLineOfFire(const FGridCoordinate& from, const FGridCoordinate& to) const
{
	if (!IsValid(from) || !IsValid(to))
	{
		return false;
	}

	// Doubled coordinates: the centre of tile (x, y) is (2x + 1, 2y + 1), its square spans [2x, 2x + 2].
	const int64 ax = 2 * static_cast<int64>(from.x) + 1;
	const int64 ay = 2 * static_cast<int64>(from.y) + 1;
	const int64 dx = 2 * static_cast<int64>(to.x - from.x);
	const int64 dy = 2 * static_cast<int64>(to.y - from.y);

	// 1. The segment enters the inside of a sight-blocking tile.
	const int32 minX = std::min(from.x, to.x);
	const int32 maxX = std::max(from.x, to.x);
	const int32 minY = std::min(from.y, to.y);
	const int32 maxY = std::max(from.y, to.y);
	for (int32 y = minY; y <= maxY; ++y)
	{
		for (int32 x = minX; x <= maxX; ++x)
		{
			const FGridCoordinate tile{x, y};
			if (tile == from || tile == to || !GetTile(x, y)->blocksSight)
			{
				continue;
			}
			FFraction entry;
			if (EntersTile(ax, ay, dx, dy, x, y, entry))
			{
				return false;
			}
		}
	}

	// 2. The segment runs exactly through a grid corner with a sight-blocking tile on each side.
	if (dx != 0 && dy != 0)
	{
		const int64 sx = dx > 0 ? 1 : -1;
		const int64 sy = dy > 0 ? 1 : -1;
		for (int64 cornerX = 2 * static_cast<int64>(minX) + 2; cornerX <= 2 * static_cast<int64>(maxX);
		     cornerX += 2)
		{
			const int64 along = (cornerX - ax) * dy;
			if (along % dx != 0)
			{
				continue;
			}
			const int64 cornerY = ay + along / dx;
			if (cornerY % 2 != 0)
			{
				continue;
			}
			const int64 cx = cornerX / 2;
			const int64 cy = cornerY / 2;
			const int32 behindX = static_cast<int32>(sx > 0 ? cx - 1 : cx);
			const int32 behindY = static_cast<int32>(sy > 0 ? cy - 1 : cy);
			const int32 aheadX = static_cast<int32>(sx > 0 ? cx : cx - 1);
			const int32 aheadY = static_cast<int32>(sy > 0 ? cy : cy - 1);
			if (BlocksSight(aheadX, behindY) && BlocksSight(behindX, aheadY))
			{
				return false;
			}
		}
	}

	return true;
}

void FGrid::GetTilesOnLine(const FGridCoordinate& from, const FGridCoordinate& to,
                           std::vector<FGridCoordinate>& tiles) const
{
	tiles.clear();
	if (!IsValid(from) || !IsValid(to))
	{
		return;
	}

	// The same exact segment test as HasLineOfFire (doubled coordinates, integer fractions): a tile is on the line
	// when the segment from centre to centre enters its inside. The ends never count; a segment that only touches a
	// corner or runs along an edge does not enter the tiles beside it.
	const int64 ax = 2 * static_cast<int64>(from.x) + 1;
	const int64 ay = 2 * static_cast<int64>(from.y) + 1;
	const int64 dx = 2 * static_cast<int64>(to.x - from.x);
	const int64 dy = 2 * static_cast<int64>(to.y - from.y);

	struct FHit
	{
		FGridCoordinate tile;
		FFraction entry;
	};
	std::vector<FHit> hits;
	for (int32 y = std::min(from.y, to.y); y <= std::max(from.y, to.y); ++y)
	{
		for (int32 x = std::min(from.x, to.x); x <= std::max(from.x, to.x); ++x)
		{
			const FGridCoordinate tile{x, y};
			if (tile == from || tile == to)
			{
				continue;
			}
			FFraction entry;
			if (EntersTile(ax, ay, dx, dy, x, y, entry))
			{
				hits.push_back({tile, entry});
			}
		}
	}
	// Nearest to `from` first; two tiles entered at the same moment keep the row-major order of the scan.
	std::stable_sort(hits.begin(), hits.end(), [](const FHit& a, const FHit& b) { return Less(a.entry, b.entry); });
	for (const FHit& hit : hits)
	{
		tiles.push_back(hit.tile);
	}
}

void FGrid::GetFiringTiles(const FGridCoordinate& from, std::vector<FGridCoordinate>& tiles) const
{
	tiles.clear();
	tiles.push_back(from);
	if (!mLineOfFire || !IsValid(from))
	{
		return;
	}

	static constexpr int32 kDirections[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	for (const auto& cover : kDirections)
	{
		if (!BlocksSight(from.x + cover[0], from.y + cover[1]))
		{
			continue;
		}
		for (const auto& side : kDirections)
		{
			if (side[0] * cover[0] + side[1] * cover[1] != 0)
			{
				continue;  // only the two sideways steps
			}
			const int32 x = from.x + side[0];
			const int32 y = from.y + side[1];
			const FTileData* tile = TryGetTile(x, y);
			if (!tile || tile->blocksSight || tile->IsWeightBlocked() || BlocksSight(x + cover[0], y + cover[1]))
			{
				continue;
			}
			const FGridCoordinate step{x, y};
			if (std::ranges::find(tiles, step) == tiles.end())
			{
				tiles.push_back(step);
			}
		}
	}
}

bool FGrid::FindShot(const FGridCoordinate& from, const FGridCoordinate& to, int32 minRange, int32 maxRange,
                     FGridCoordinate& fireTile) const
{
	std::vector<FGridCoordinate> tiles{from};
	if (maxRange > 1)
	{
		GetFiringTiles(from, tiles);
	}
	for (const FGridCoordinate& tile : tiles)
	{
		const int32 distance = std::abs(to.x - tile.x) + std::abs(to.y - tile.y);
		if (distance >= minRange && distance <= maxRange && (!mLineOfFire || HasLineOfFire(tile, to)))
		{
			fireTile = tile;
			return true;
		}
	}
	return false;
}

void FGrid::SetLineOfFireEnabled(bool enabled)
{
	mLineOfFire = enabled;
}

bool FGrid::IsLineOfFireEnabled() const
{
	return mLineOfFire;
}

void FGrid::SetTile(int32 x, int32 y, int8_t weight, int32 tag)
{
	if (!IsValid(x, y))
	{
		return;
	}

	FTileData* tile = GetTile(x, y);
	tile->weight = weight;
	tile->tag = tag;
}
