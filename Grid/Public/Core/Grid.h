#pragma once
#include "Platform/GridTypes.h"
#include "Enums/Teams.h"
#include <unordered_map>
#include <vector>

class FGridEntity;

class GRID_API FGrid
{
public:
	struct FGridCoordinate
	{
		int32 x = 0;
		int32 y = 0;

		constexpr FGridCoordinate() = default;

		constexpr FGridCoordinate(int32 x, int32 y) : x(x), y(y)
		{
		}

		constexpr FGridCoordinate operator+(const FGridCoordinate& Other) const
		{
			return FGridCoordinate(x + Other.x, y + Other.y);
		}

		constexpr FGridCoordinate operator-(const FGridCoordinate& Other) const
		{
			return FGridCoordinate(x - Other.x, y - Other.y);
		}

		FGridCoordinate& operator+=(const FGridCoordinate& Other)
		{
			x += Other.x;
			y += Other.y;
			return *this;
		}

		FGridCoordinate& operator-=(const FGridCoordinate& Other)
		{
			x -= Other.x;
			y -= Other.y;
			return *this;
		}

		bool operator==(const FGridCoordinate& Other) const
		{
			return x == Other.x && y == Other.y;
		}

		bool operator!=(const FGridCoordinate& Other) const
		{
			return !(*this == Other);
		}
	};

	struct FTileData
	{
		FTileData(uint16_t x, uint16_t y) :
			coord(x, y),
			unit(nullptr)
		{
		}

		const FGridCoordinate coord;
		int8_t weight = 0;
		// Opaque terrain label owned by the client (forest, fort...). Never read by pathing, blocking or LOS.
		int32 tag = 0;
		// Blocks line of fire (HasLineOfFire) only. Independent of weight and tag: a river can be impassable and
		// still let shots through, a pillar blocks both.
		bool blocksSight = false;
		FGridEntity* unit;

		bool IsBlocked() const
		{
			return weight < 0 || unit != nullptr;
		}

		bool IsWeightBlocked() const
		{
			return weight < 0;
		}
	};

	static constexpr int8_t kImpassableWeight = -1;

	FGrid() = default;
	FGrid(uint16_t width, uint16_t height);
	uint16_t GetWidth() const;
	uint16_t GetHeight() const;
	bool IsValid(int32 x, int32 y) const;
	bool IsValid(const FGridCoordinate& coord) const;
	size_t TryGetIndex(int32 x, int32 y) const;
	bool IsBlocked(int32 x, int32 y) const;
	bool IsBlocked(const FGridCoordinate& coord) const;
	const FTileData* TryGetTile(int32 x, int32 y) const;
	const FTileData* TryGetTile(const FGridCoordinate& coord) const;
	void GetNeighbours(const FGridCoordinate& coord, std::vector<FGridCoordinate>& neighbours, uint16_t size = 1,
	                   bool bIncludeCenter = false) const;
	// passThroughTeam: when not Null (and checkBlockedTiles is set), units of that team can be crossed but the
	// search never ends on them. Null keeps every unit blocking.
	void GetWeightedNeighbours(const FGridCoordinate& coord, std::vector<FGridCoordinate>& neighbours,
	                           uint16 size, bool checkBlockedTiles, ETeams passThroughTeam = ETeams::Null) const;
	int32 GetDistance(FGridCoordinate origin, FGridCoordinate destination) const;
	int32 GetWeightedDistance(FGridCoordinate Start, FGridCoordinate Destination, bool checkBlockedTiles,
	                          ETeams passThroughTeam = ETeams::Null) const;
	bool HasLineOfSight(const FGridCoordinate& start, const FGridCoordinate& end, bool checkBlockedTiles) const;
	void GetVisibleTiles(const FGridCoordinate& origin, int32 range, std::vector<FGridCoordinate>& visibleTiles, bool checkBlockedTiles) const;
	bool GetPath(const FGridCoordinate& start, const FGridCoordinate& end, uint16 size,
	             std::vector<FGridCoordinate>& path);
	bool GetWeightedPath(const FGridCoordinate& start, const FGridCoordinate& end, std::vector<FGridCoordinate>& path,
	                     uint16 size, bool checkBlockedTiles) const;

	FGridCoordinate GetUnitPosition(const FGridEntity* actor) const;
	void GetUnitsOnArea(const std::vector<FGridCoordinate>& area, std::vector<const FGridEntity*>& units,
	                    ETeams filterMask) const;
	bool MoveUnitToTile(const FGridCoordinate& coord, FGridEntity* actor);
	void RemoveUnitFromTile(const FGridEntity* target);
	// Drops every unit from the grid (tiles and position map). Tile weights are kept.
	void ClearUnits();
	// Drops one unit completely: its tile (if it points at it) and its position record. Use it before destroying an
	// entity; RemoveUnitFromTile keeps the record. Null or unknown units are ignored.
	void ForgetUnit(const FGridEntity* target);
	// State history: the position the grid has recorded for `actor`, without logging when there is none. Returns
	// false when the actor has no record. The tile at `position` may not point back at the actor.
	bool TryGetRecordedPosition(const FGridEntity* actor, FGridCoordinate& position) const;
	// State history: records `actor` at `coord`. With onTile the tile points at the actor too (a normal placement);
	// without it only the position record is made. If the actor already had a record, the tile it pointed at is
	// released first. Returns false and changes nothing for a null actor, an out-of-bounds coordinate, or (with
	// onTile) a tile that holds another unit. Weights are not checked: a unit may stand on a tile that became
	// impassable after it arrived, and a restore must be able to bring that state back.
	bool RestoreUnitPosition(FGridEntity* actor, const FGridCoordinate& coord, bool onTile);
	void SetTileWeight(int32 x, int32 y, int8_t weight);
	// Out-of-bounds coordinates are ignored.
	void SetTileTag(int32 x, int32 y, int32 tag);
	// Returns 0 (the default tag) for out-of-bounds coordinates.
	int32 GetTileTag(int32 x, int32 y) const;
	// Convenience for map loading: sets weight and tag in one call.
	void SetTile(int32 x, int32 y, int8_t weight, int32 tag);
	// Out-of-bounds coordinates are ignored.
	void SetTileBlocksSight(int32 x, int32 y, bool blocksSight);
	// False for out-of-bounds coordinates.
	bool BlocksSight(int32 x, int32 y) const;
	// Line of fire between the centres of two tiles: blocked when the segment passes through the inside of a
	// sight-blocking tile (other than the two end tiles), or runs exactly through a grid corner whose two side tiles
	// both block sight. Running along a tile edge does not enter it. Symmetric: HasLineOfFire(a, b) ==
	// HasLineOfFire(b, a). Units never block. False when either tile is outside the grid.
	bool HasLineOfFire(const FGridCoordinate& from, const FGridCoordinate& to) const;
	// The tiles the segment from the centre of `from` to the centre of `to` passes through (feature 35, occlusion):
	// the tiles whose inside it enters, nearest to `from` first, without `from` and `to`. Same exact test as
	// HasLineOfFire: touching a corner or running along an edge does not enter a tile. Independent of the line-of-fire
	// switch, of sight flags and of units (the client looks at what stands on each tile). Empty when either tile is
	// outside the grid.
	void GetTilesOnLine(const FGridCoordinate& from, const FGridCoordinate& to,
	                    std::vector<FGridCoordinate>& tiles) const;
	// The tiles a ranged unit standing on `from` can shoot from (feature 15): `from` first, then, with line of fire
	// on, the tiles it can lean out to. It leans around the end of a sight-blocking tile beside it: one step sideways,
	// onto a tile that is walkable and does not block sight, where the tile diagonal to `from` on that side does not
	// block sight either. Units are ignored: leaning out is not a move.
	void GetFiringTiles(const FGridCoordinate& from, std::vector<FGridCoordinate>& tiles) const;
	// Finds where a weapon with this band, held on `from`, can shoot `to` from: `from` itself or, when maxRange is
	// above 1, a lean-out tile. The distance is measured from that tile, which also needs line of fire (when on).
	bool FindShot(const FGridCoordinate& from, const FGridCoordinate& to, int32 minRange, int32 maxRange,
	              FGridCoordinate& fireTile) const;
	// When on, attack queries (GetAttackArea, GetAttackableTargets*) and FBattleController::AttackUnitWithWeapon
	// drop the tiles without line of fire. Off by default.
	void SetLineOfFireEnabled(bool enabled);
	bool IsLineOfFireEnabled() const;

private:
	struct FQueueNode
	{
		uint32 index;
		uint16 distance;
	};

	struct FPathNode
	{
		uint32 index;
		uint32 cost;

		bool operator>(const FPathNode& Other) const
		{
			return cost > Other.cost;
		}
	};

	std::vector<FTileData> mTiles;
	const uint16_t mWidth = 0;
	const uint16_t mHeight = 0;
	std::vector<uint16> mDistance;
	mutable uint32 mCurrentGeneration = 0;
	mutable std::vector<uint16> mGCost;
	mutable std::vector<int32> mParents;
	mutable std::vector<uint32> mVisitedGeneration;
	mutable std::vector<uint32> mDiscoveredGeneration;
	std::vector<uint32> mQueue;
	std::unordered_map<FGridEntity*, FGridCoordinate> mActorPositions;
	bool mLineOfFire = false;

	void AddGeneration() const;
	FTileData* GetTile(int32 x, int32 y);
	FTileData* GetTile(const FGridCoordinate& coord);
	const FTileData* GetTile(int32 x, int32 y) const;
	const FTileData* GetTile(const FGridCoordinate& coord) const;
	size_t GetIndex(int32 x, int32 y) const;
	size_t GetIndex(const FGridCoordinate& coord) const;
	bool IsVisited(uint32 Index) const;
	static uint16 Heuristic(const FGridCoordinate& A, const FGridCoordinate& B);
	bool IsDiscovered(uint32 index) const;

	template <class TGoalPredicate, class THeuristic>
	bool RunWeightedSearch(const FGridCoordinate& start, uint16 maxCost, TGoalPredicate&& goalPredicate,
	                       THeuristic&& heuristic, bool checkBlockedTiles = true,
	                       ETeams passThroughTeam = ETeams::Null) const;
};
