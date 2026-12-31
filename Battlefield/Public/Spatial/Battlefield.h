#pragma once
#include "Platform/CoreTypes.h"
#include "Core/Grid.h"
#include "Core/TerrainEdit.h"
#include "Core/HeightMap.h"
#include "Enums/Teams.h"
#include "Math/GridShapes.h"
#include "Math/Vector.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// The spatial state of a battlefield: terrain, units and queries. It holds no combat rules and no pointers to
// game objects: everything is data addressed by ids, so a copy is a fully independent battlefield.

struct FSpot
{
	int32 layer = 0;
	int32 x = 0;
	int32 y = 0;

	FGrid::FGridCoordinate Coord() const { return {x, y}; }
	bool operator==(const FSpot& other) const { return layer == other.layer && x == other.x && y == other.y; }
	bool operator!=(const FSpot& other) const { return !(*this == other); }
};

enum class ECover : uint8
{
	None,
	Half,
	Full
};

enum class EDirection : uint8
{
	East, // +x
	South, // +y
	West,
	North
};

enum class EEdgeKind : uint8
{
	Open,
	Wall, // blocks movement and sight
	Window, // blocks movement; half cover
	DoorClosed, // blocks movement and sight
	DoorOpen,
	Low // blocks movement; half cover
};

struct FEdgeRecord
{
	FSpot spot;
	EDirection side = EDirection::East;
	EEdgeKind kind = EEdgeKind::Wall;
};

struct FTerrainType
{
	int32 id = 0;
	std::string name;
	int8 moveWeight = 0; // FGrid tile weight; negative is impassable
	bool blocksSight = false;
	int32 concealment = 0; // client meaning (percent, level...)
	uint32 environment = 0; // client bit flags (wet, dark, flammable...)
	// Height of a sight blocker above its ground. 0 = blocks sight at any height; cover then treats it as 2 high.
	float sightHeight = 0.0f;
	ECover cover = ECover::None; // given to whoever stands in or behind the cell
};

// How something moves. The defaults ignore heights.
struct FMoveRules
{
	EAdjacency adjacency = EAdjacency::Four;
	float maxStepUp = 1.0e9f; // highest rise between two cell heights
	float maxDrop = 1.0e9f; // highest fall
	float maxSlope = 90.0f; // steepest cell that may be entered, in degrees
	float climbCost = 0.0f; // extra cost per world unit climbed
	float tileSize = 1.0f;
};

struct FPathResult
{
	std::vector<FSpot> spots; // origin positions, start included
	float cost = 0.0f;
};

struct FUnitRecord
{
	uint32 id = 0; // 0 is invalid
	ETeams team = ETeams::Neutral;
	FSpot origin;
	// Tiles the unit covers, as offsets from origin at rotation 0.
	std::vector<FGrid::FGridCoordinate> footprint{{0, 0}};
	int32 rotation = 0; // quarter turns clockwise (x right, y down), 0..3
	float height = 1.0f; // vertical size above its ground
};

// A thing on the map: vegetation, rock, debris, trench, building. The DLL never interprets `kind`.
struct FEnvironmentObject
{
	int32 id = 0; // 0 is invalid
	std::string kind;
	FSpot origin;
	std::vector<FGrid::FGridCoordinate> footprint{{0, 0}};
	int32 rotation = 0;
	float zOffset = 0.0f; // bottom above the ground of each cell
	float height = 1.0f;
	bool blocksMove = false; // nothing solid may share its space
	bool blocksSight = false;
	int8 extraCost = 0; // added to the price of entering a covered cell (>= 0)
	ECover cover = ECover::None;
	float maxSlope = 90.0f; // steepest cell it may stand on, degrees (cells are 1 unit wide); 0 = flat only
	bool alignToSurface = false; // tilts with the ground instead of standing upright
};

// Where an object sits on its ground.
struct FObjectPose
{
	float elevation = 0.0f; // bottom of the object
	FVector normal{0.0, 0.0, 1.0}; // its up direction
};

enum class EWallTop : uint8
{
	Follow, // the top runs parallel to the ground
	Level, // one straight top, above the highest ground of the whole wall
	Stepped // each segment is straight; neighbours overlap
};

struct FWallSegmentRef
{
	FSpot spot;
	EDirection side = EDirection::East;
};

// A wall along cell sides. Each segment must touch an earlier one.
struct FWallRun
{
	int32 id = 0; // > 0
	std::vector<FWallSegmentRef> segments; // one layer
	float height = 2.0f;
	EWallTop top = EWallTop::Follow;
};

// One segment's shape: it runs between two grid corners.
struct FWallPiece
{
	FGrid::FGridCoordinate from;
	FGrid::FGridCoordinate to;
	float baseFrom = 0.0f;
	float baseTo = 0.0f;
	float topFrom = 0.0f;
	float topTo = 0.0f;
};

enum class ETerrainIssue : uint8
{
	ObjectTooSteep, // id is the object
	FoundationBroken, // a levelled foundation's ground would no longer be at its top
	FoundationBuried, // ground would rise through the top of a foundation
	RampTooSteep // id is the ramp
};

enum class EFoundationTerrain : uint8
{
	Keep, // the ground stays; the foundation is a level slab over it
	Level, // the ground under it is levelled to its top
	LevelAndBlend // also eases the ground around it
};

enum class EFoundationFit : uint8
{
	Lowest,
	Mean,
	Highest
};

struct FFoundation
{
	int32 id = 0; // > 0
	int32 layer = 0;
	std::vector<FGrid::FGridCoordinate> cells;
	float elevation = 0.0f; // height of its top; levelling rounds it to a height step
	EFoundationTerrain terrain = EFoundationTerrain::Level;
	int32 blend = 1; // LevelAndBlend: rings of corners eased, 1..16
};

struct FFoundationInfo
{
	float top = 0.0f;
	float lowestGround = 0.0f; // top - lowestGround is the deepest skirt to draw
	float highestGround = 0.0f;
};

enum class ERampKind : uint8
{
	Ramp,
	Stairs
};

// A ramp or a staircase joins two surfaces; it adds a two-way link.
struct FRamp
{
	int32 id = 0; // > 0
	ERampKind kind = ERampKind::Ramp;
	FSpot from;
	FSpot to;
	float maxSlope = 35.0f; // degrees; cells are 1 unit wide
	float maxStepHeight = 0.25f; // stairs: how high one step may be
	float cost = 1.0f;
};

enum class ERampResult : uint8
{
	Ok,
	BadRecord,
	NoFloor,
	NoRise, // both ends at the same height
	TooSteep
};

struct FRampInfo
{
	float rise = 0.0f;
	float run = 0.0f; // horizontal distance between the cell centres
	float slope = 0.0f; // degrees
	int32 steps = 0; // stairs only
};

// A levelled ground floor plus storeys above it (one layer each). Its foundation has the same id.
struct FBuilding
{
	int32 id = 0; // > 0
	std::vector<FGrid::FGridCoordinate> cells; // on the ground layer
	int32 floors = 1; // 1..16, ground floor included
	float floorHeight = 3.0f;
	float maxGroundDifference = 1.0f; // rougher ground than this is refused
};

enum class EBuildingResult : uint8
{
	Ok,
	BadRecord,
	NoFloor, // outside or impassable
	Taken, // another foundation, a unit, a reservation or an object is there
	TooUneven
};

struct FTerrainIssue
{
	ETerrainIssue kind = ETerrainIssue::ObjectTooSteep;
	int32 id = 0;
};

// What stands in a cell and the vertical range it takes, above the cell's ground.
struct FOccupant
{
	bool isUnit = false;
	uint32 id = 0;
	float bottom = 0.0f;
	float top = 0.0f;
};

struct FDeploymentZone
{
	int32 id = 0; // 0 is invalid
	ETeams teams = ETeams::Null; // who may deploy here
	int32 layer = 0;
	std::vector<FGrid::FGridCoordinate> cells;
};

struct FRestrictedArea
{
	int32 id = 0; // 0 is invalid
	int32 layer = 0;
	std::vector<FGrid::FGridCoordinate> cells;
	bool blocksDeployment = true;
	bool blocksPosition = false; // nothing may stand here at all (also blocks deployment)
};

enum class EZoneOverlap : uint8
{
	Allow,
	RejectDifferentTeams,
	Reject
};

enum class EDeployResult : uint8
{
	Ok,
	InvalidUnit,
	OutOfBounds,
	Impassable,
	Occupied,
	Restricted,
	OutsideZone
};

enum class ELayerKind : uint8
{
	Ground,
	Platform,
	Underground,
	Rooftop
};

// A surface above or below others, sharing the battlefield's x and y.
struct FLayerConfig
{
	std::string name;
	ELayerKind kind = ELayerKind::Platform;
	float baseHeight = 0.0f; // added to the layer's heights
	std::vector<FGrid::FGridCoordinate> surface; // cells that have floor; the rest is empty space
};

// Stairs, ladders, ramps, holes: joins two cells that need not be neighbours.
struct FLayerLink
{
	FSpot from;
	FSpot to;
	float cost = 1.0f; // > 0
	bool oneWay = false;
};

struct FSurface
{
	int32 layer = 0;
	ELayerKind kind = ELayerKind::Ground;
	float height = 0.0f;
};

struct FBattlefieldConfig
{
	std::vector<FLayerConfig> layers; // above the ground layer, which always exists (layer 0)
	std::vector<FLayerLink> links;
	std::vector<FDeploymentZone> zones;
	std::vector<FRestrictedArea> restrictions;
	EZoneOverlap zoneOverlap = EZoneOverlap::Allow;
	uint16 width = 0;
	uint16 height = 0;
	std::vector<FTerrainType> terrainTypes; // id 0 is the plain default and need not be listed
	std::vector<int32> terrain; // row-major terrain ids; empty means all 0
	std::vector<FUnitRecord> units;
	std::vector<int16> corners; // (width + 1) x (height + 1) height steps; empty means flat
	float heightStep = 1.0f;
	std::vector<FEnvironmentObject> objects;
	std::vector<FEdgeRecord> edges;
};

enum class EBattlefieldChange : uint8
{
	Terrain,
	UnitRegistered,
	UnitRemoved,
	UnitMoved,
	Reset,
	Zone, // a deployment zone or restricted area was added or removed; id is its id
	Restriction,
	Height,
	Object, // an environment object was added, moved or removed; id is its id
	Edge,
	Layer, // a layer, its floor or a link changed
	Reservation, // a unit's reserved cells changed; id is the unit
	Structure // a wall or another built element changed; id is its id
};

struct FMoveOrder
{
	uint32 unitId = 0;
	FSpot destination;
};

enum class EMoveConflict : uint8
{
	UnknownUnit,
	DuplicateUnit,
	SharedDestination, // two orders end on the same cell
	Crossing, // two units swap places, or cross on a diagonal
	Occupied, // a unit that does not move is there
	Reserved, // someone else holds the cell
	Blocked // outside, no floor, impassable, restricted, object or wall
};

struct FMoveConflict
{
	EMoveConflict reason = EMoveConflict::Blocked;
	uint32 unitId = 0;
	uint32 otherId = 0; // 0 when no other unit is involved
	FSpot spot;
};

struct FBattlefieldChange
{
	EBattlefieldChange type = EBattlefieldChange::Reset;
	uint32 id = 0; // unit id when it concerns one
	FSpot spot;
};

struct FRegionReport
{
	std::vector<FSpot> spots;
	std::vector<uint32> units; // ascending ids, each once
	std::vector<int32> terrainIds; // ascending, each once
	std::vector<int32> objects; // ascending ids, each once
};

class BATTLEFIELD_API FBattlefield
{
public:
	using FCoord = FGrid::FGridCoordinate;

	FBattlefield(); // empty, 0 x 0
	// Adopts the terrain (weights, tags, sight flags) of an existing grid. Its units are not taken over.
	explicit FBattlefield(const FGrid& grid);
	// Copies are independent. Listeners are not copied.
	FBattlefield(const FBattlefield& other);
	FBattlefield& operator=(const FBattlefield& other);
	~FBattlefield();

	// Builds from a config. On failure returns false, sets `error` and leaves `out` unchanged. The loaded state
	// becomes the initial state.
	static bool Load(const FBattlefieldConfig& config, FBattlefield& out, std::string* error = nullptr);

	uint16 GetWidth() const;
	uint16 GetHeight() const;
	int32 GetLayerCount() const;
	bool IsValid(const FSpot& spot) const;
	// The grid of a layer (terrain only: it holds no units). Null for a bad layer.
	const FGrid* GetGrid(int32 layer = 0) const;

	// Appends one line per inconsistency; true when there is none.
	bool Validate(std::vector<std::string>& problems) const;

	// The current state becomes the one Reset() returns to. Construction also does this.
	void MarkInitialState();
	void Reset();

	// Terrain
	bool DefineTerrain(const FTerrainType& type); // adds or replaces; re-applies to the cells using it
	const FTerrainType* FindTerrain(int32 id) const;
	bool SetTerrain(const FSpot& spot, int32 terrainId); // false for a bad spot or unknown id
	int32 GetTerrain(const FSpot& spot) const; // 0 outside

	// Units
	bool RegisterUnit(const FUnitRecord& unit);
	bool RemoveUnit(uint32 id);
	bool MoveUnit(uint32 id, const FSpot& destination);
	const FUnitRecord* GetUnit(uint32 id) const; // valid until the next change
	std::vector<uint32> GetUnitIds() const;
	uint32 GetUnitAt(const FSpot& spot) const; // 0 when free
	// Tiles a footprint covers with its origin on `origin`.
	static std::vector<FSpot> CellsOf(const FUnitRecord& unit);
	std::vector<FSpot> GetUnitCells(uint32 id) const;
	// Every cell of `unit` is inside, passable and free (or already held by `unit` itself).
	bool CanOccupy(const FUnitRecord& unit) const;

	// Queries
	void GetNeighbours(const FSpot& spot, EAdjacency adjacency, std::vector<FSpot>& out) const;
	void GetArea(int32 layer, const std::vector<FCoord>& cells, FRegionReport& out) const;
	void GetRegion(int32 layer, const FCoord& a, const FCoord& b, FRegionReport& out) const; // rectangle
	void GetUnitsInRadius(const FSpot& center, int32 radius, EDistanceMetric metric, std::vector<uint32>& out) const;
	// Up to `count` units of `teams` on the same layer, nearest first (ties by id).
	void GetNearestUnits(const FSpot& from, int32 count, EDistanceMetric metric, ETeams teams,
	                     std::vector<uint32>& out) const;
	// Smallest distance between two cells of the units; -1 when unknown or on different layers.
	double GetUnitDistance(uint32 a, uint32 b, EDistanceMetric metric) const;
	bool AreAdjacent(uint32 a, uint32 b, EAdjacency adjacency) const;
	// True when some cell of each unit shares a row, a column or a diagonal.
	bool AreAligned(uint32 a, uint32 b) const;
	bool Overlaps(uint32 id, const std::vector<FSpot>& cells) const;

	// Deployment zones. Adding fails for a bad or used id, no team, no cells, a cell outside the battlefield or an
	// overlap the rule forbids.
	void SetZoneOverlapRule(EZoneOverlap rule); // applies to zones added later
	bool AddZone(const FDeploymentZone& zone);
	bool RemoveZone(int32 id);
	const FDeploymentZone* GetZone(int32 id) const;
	std::vector<int32> GetZonesAt(const FSpot& spot) const;
	std::vector<int32> GetZonesOfTeam(ETeams team) const;
	std::vector<FSpot> GetZoneOverlap(int32 a, int32 b) const;
	// Deployable cells of the zone (no unit, passable, not restricted) and cells held by a unit. Cells that are
	// empty but impassable or restricted are in neither list.
	bool GetZoneOccupancy(int32 id, std::vector<FSpot>& freeCells, std::vector<FSpot>& occupied) const;

	// Restricted areas. Adding one that blocks positions fails while a unit stands inside.
	bool AddRestriction(const FRestrictedArea& area);
	bool RemoveRestriction(int32 id);
	bool IsRestricted(const FSpot& spot, bool forDeployment) const;

	// Every cell of the unit must be inside a zone of its team.
	EDeployResult CheckDeployment(const FUnitRecord& unit) const;
	bool Deploy(const FUnitRecord& unit); // CheckDeployment + RegisterUnit

	// Heights
	const FHeightMap* GetHeights(int32 layer = 0) const; // null for a bad layer
	bool SetHeights(int32 layer, const FHeightMap& heights); // same size as the battlefield
	float GetElevation(const FSpot& spot) const; // 0 outside
	float GetElevationDelta(const FSpot& from, const FSpot& to) const; // from - to
	float GetUnitElevationDelta(uint32 a, uint32 b) const; // at their origins; 0 when unknown

	// Objects on uneven ground. Objects stand on the ground and follow it when it changes.
	bool GetObjectPose(int32 id, FObjectPose& out) const;
	// Origins (row-major) of free width x height areas of open ground whose heights differ by at most `tolerance`.
	std::vector<FSpot> FindFlatAreas(int32 layer, int32 width, int32 height, float tolerance = 0.0f) const;
	// What new heights on a layer would break. CommitTerrain, UndoTerrain and RedoTerrain refuse such heights;
	// SetHeights does not check.
	std::vector<FTerrainIssue> CheckTerrain(int32 layer, const FHeightMap& heights) const;

	// Walls. Adding fails for a used or bad id, a bad or taken side, a gap, or a unit standing across a segment.
	// SetEdge may then turn a segment into a door or window, but not open it: remove the wall for that.
	bool AddWall(const FWallRun& wall);
	bool RemoveWall(int32 id);
	const FWallRun* GetWall(int32 id) const;
	std::vector<FWallPiece> GetWallGeometry(int32 id) const; // from the current ground

	// Foundations. Adding, moving or removing is all or nothing. Adding fails when cells are not open ground, are
	// founded already or hold a unit, reservation or object. Adding and moving fail when the new ground would break
	// something (CheckTerrain) that was fine before.
	bool AddFoundation(const FFoundation& foundation);
	bool SetFoundationElevation(int32 id, float elevation); // floors of its building move with it
	// Puts the old ground back (corners changed since are left). False while a building stands on it, or when the
	// old ground would break something.
	bool RemoveFoundation(int32 id);
	const FFoundation* GetFoundation(int32 id) const;
	bool GetFoundationInfo(int32 id, FFoundationInfo& out) const;
	// The height a foundation on these cells would take from the ground under it; 0 for no valid cell.
	float SuggestFoundationElevation(int32 layer, const std::vector<FCoord>& cells, EFoundationFit fit) const;

	// Ramps and stairs
	ERampResult CheckRamp(const FRamp& ramp, FRampInfo* info = nullptr) const;
	bool AddRamp(const FRamp& ramp); // needs CheckRamp == Ok and a free id
	bool RemoveRamp(int32 id);

	// Buildings. Upper floors are new layers; join them with ramps or stairs.
	EBuildingResult CheckBuilding(const FBuilding& building) const;
	bool AddBuilding(const FBuilding& building);
	// Demolishes: its storeys (with their walls, ramps and links) and its foundation go, and the ground returns.
	// False while a unit, object, reservation, zone, restriction or foundation is on an upper floor. Layer numbers
	// do not change: an emptied layer stays and the next AddLayer reuses it.
	bool RemoveBuilding(int32 id);
	// Layer of a storey (0 = ground floor); -1 when unknown.
	int32 GetBuildingLayer(int32 id, int32 floor) const;
	// Cells reachable from `spot` by side steps without crossing any edge (wall, door, window): its room.
	std::vector<FSpot> GetRoom(const FSpot& spot) const;

	// Terrain editing (Core/TerrainEdit.h): put an edit session, or an undo step, on a layer's heights. False when
	// the layer no longer holds what the session or history expects; nothing changes then. After an undo, a redo or
	// any other height change, start a new session: an open one is out of date and its commit is refused.
	bool CommitTerrain(int32 layer, FTerrainEditSession& session, FTerrainHistory* history = nullptr);
	bool UndoTerrain(int32 layer, FTerrainHistory& history);
	bool RedoTerrain(int32 layer, FTerrainHistory& history);

	// Movement. A unit cannot pass through units, impassable terrain or restricted cells, and a diagonal step needs
	// both side cells open. A step costs 1 + terrain weight + climbCost * rise (diagonals cost the same).
	bool CanStep(uint32 unitId, const FSpot& destination, const FMoveRules& rules) const; // destination adjacent
	bool FindPath(uint32 unitId, const FSpot& goal, const FMoveRules& rules, FPathResult& out,
	              float maxCost = 1.0e9f) const;
	void GetReachable(uint32 unitId, float budget, const FMoveRules& rules, std::vector<FSpot>& out) const;

	// Sight from eyeHeight above the ground of `from` to targetHeight above `to`, on one layer. Ground and sight
	// blockers that reach above the line stop it; two blockers squeezing a corner stop it. Symmetric when the two
	// heights are swapped with the ends.
	bool HasLineOfSight(const FSpot& from, const FSpot& to, float eyeHeight = 1.0f, float targetHeight = 1.0f) const;
	// The cells that stop that line.
	std::vector<FSpot> GetSightBlockers(const FSpot& from, const FSpot& to, float eyeHeight = 1.0f,
	                                    float targetHeight = 1.0f) const;

	// Orientation. Offsets turn around the origin; a turn that does not fit is refused. A turn is announced as
	// UnitMoved with the same origin.
	static FCoord Rotate(const FCoord& offset, int32 rotation);
	bool RotateUnit(uint32 id, int32 rotation);

	// Environment objects. Adding or moving fails for a bad record, a cell outside, or a blocking object that would
	// share space with a unit or another blocking object.
	bool AddObject(const FEnvironmentObject& object);
	bool MoveObject(int32 id, const FSpot& origin, int32 rotation);
	bool RemoveObject(int32 id);
	const FEnvironmentObject* GetObject(int32 id) const;
	const std::vector<int32>& GetObjectsAt(const FSpot& spot) const; // valid until the next change
	static std::vector<FSpot> CellsOf(const FEnvironmentObject& object);
	// Units and objects of a cell, lowest first.
	std::vector<FOccupant> GetOccupants(const FSpot& spot) const;
	// True when something solid takes part of [bottom, top) above the ground of the cell.
	bool Collides(const FSpot& spot, float bottom, float top, uint32 ignoreUnit = 0, int32 ignoreObject = 0) const;

	// Movement limits kept with a unit; FindPath without rules uses them.
	bool SetMoveRules(uint32 unitId, const FMoveRules& rules);
	FMoveRules GetMoveRules(uint32 unitId) const;
	bool FindPath(uint32 unitId, const FSpot& goal, FPathResult& out, float maxCost = 1.0e9f) const;

	// Walls, doors and windows on the sides of cells. A side is shared: both cells see the same edge. Open removes
	// it. False for a bad spot.
	bool SetEdge(const FSpot& spot, EDirection side, EEdgeKind kind);
	EEdgeKind GetEdge(const FSpot& spot, EDirection side) const; // Open outside
	bool SetDoorOpen(const FSpot& spot, EDirection side, bool open); // false when that edge is no door

	// Cover. A cell's own cover is the best of its terrain and objects. Against an attacker only the target's sides
	// facing it count: the edge there or the neighbour cell (cover, sight blocker or higher ground), except the cell
	// the attacker stands on. The side is the one the attacker is mostly on; on an exact diagonal both count and the
	// lower one wins (flanking). An attacker looking down over a source from at least one unit above its top lowers
	// that level by one. The target's own cell cover counts from every side.
	ECover GetCellCover(const FSpot& spot) const;
	ECover GetCover(const FSpot& target, const FSpot& attacker) const;
	ECover GetSideCover(const FSpot& spot, EDirection side) const; // without an attacker
	// Lowest cover over the unit's cells against the attacker.
	ECover GetUnitCover(uint32 unitId, const FSpot& attacker) const;
	// Cover in front, right, back and left of the unit; rotation 0 faces East.
	bool GetUnitFacingCover(uint32 unitId, ECover (&out)[4]) const;

	// Layers. A new layer has floor only on the cells given. Sight does not pass between layers.
	int32 AddLayer(const FLayerConfig& layer); // returns its index, -1 when a cell is outside
	ELayerKind GetLayerKind(int32 layer) const;
	std::string GetLayerName(int32 layer) const;
	bool SetSurface(const FSpot& spot, bool present); // false outside, or when something stands there
	bool HasSurface(const FSpot& spot) const;
	// Every floor at (x, y), lowest first.
	std::vector<FSurface> GetSurfacesAt(int32 x, int32 y) const;
	// Links are used by CanStep, FindPath and GetReachable. Both ends need floor. A link ignores edges and the
	// height rules; its cost plus the terrain weight where the unit arrives is paid.
	// A Layer notice carries the changed spot, or cell (0, 0) of a new layer.
	bool AddLink(const FLayerLink& link);
	bool RemoveLink(const FSpot& from, const FSpot& to);
	const std::vector<FLayerLink>& GetLinks() const;

	// Reservations hold cells for a registered unit: nobody else can stand there and no blocking object can be put
	// there. They last until released or the unit is removed. Reserve replaces the unit's previous cells, all or
	// nothing. Any cells may be held: a large unit that wants room to arrive passes its whole footprint there.
	bool Reserve(uint32 unitId, const std::vector<FSpot>& cells);
	bool Release(uint32 unitId); // false when it held nothing
	uint32 GetReservation(const FSpot& spot) const; // unit id, 0 when free
	std::vector<FSpot> GetReservedCells(uint32 unitId) const;

	// Simultaneous moves. Units may follow each other into the cells they leave, but two one-step moves may not swap
	// or cross. Longer jumps are placements, like MoveUnit: only the destination is checked.
	std::vector<FMoveConflict> CheckMoves(const std::vector<FMoveOrder>& orders) const;
	// All orders or none. On success the movers' reservations are released.
	bool ApplyMoves(const std::vector<FMoveOrder>& orders, std::vector<FMoveConflict>* conflicts = nullptr);

	// Runs `edits`; when it returns false or throws, every change it made is undone. Notices are delivered after the
	// outermost transaction succeeds and dropped when it fails. MarkInitialState is ignored inside.
	bool Transact(const std::function<bool(FBattlefield&)>& edits);

	// Change notices. Listeners run after the change; they must not change the battlefield.
	using FListener = std::function<void(const FBattlefieldChange&)>;
	int32 Subscribe(FListener listener);
	void Unsubscribe(int32 handle);

private:
	friend class FBattlefieldCodec; // saves and restores the state
	struct FState;

	struct FSearchNode
	{
		FSpot spot;
		FSpot parent;
		float cost = 0.0f;
		bool done = false;
	};

	static bool AreSane(const FMoveRules& rules); // no negative limits, a positive tile size
	// Foundation and ramp parts of CheckTerrain; `heights` must fit the layer.
	std::vector<FTerrainIssue> CheckStructures(int32 layer, const FHeightMap& heights) const;
	void LevelGround(const FFoundation& foundation);
	void RestoreGround(const FFoundation& foundation);
	std::vector<FTerrainIssue> CurrentIssues() const; // CheckTerrain of every layer as it is
	bool BreaksNothing(const std::vector<FTerrainIssue>& before) const; // no issue that was not there
	bool IsInUse(const FSpot& spot) const; // a unit, reservation or object is there
	bool IsFounded(const FSpot& spot) const; // some foundation covers it
	bool IsOpenGround(const FSpot& spot) const; // inside, with floor and passable terrain
	bool IsSplitByEdge(const std::vector<FSpot>& body) const; // a wall or door runs through it
	int32 GroundWeight(const std::vector<FSpot>& cells) const; // the worst terrain and object cost under them
	static uint64 EdgeKey(const FSpot& spot, EDirection side);
	// True when an edge stops movement (or sight) between two cells that touch by a side or a corner.
	bool EdgesBlock(const FSpot& a, const FSpot& b, bool forSight) const;
	ECover SideCover(const FSpot& spot, EDirection side, float attackerGround, const FSpot* attacker) const;
	bool CanPlace(const FEnvironmentObject& object) const;
	void IndexObject(const FEnvironmentObject& object, bool add);
	// Cost of moving `unit` to the adjacent `destination`; negative when it may not.
	float StepCost(const FUnitRecord& unit, const FSpot& destination, const FMoveRules& rules,
	               std::vector<FSpot>& cells) const; // `cells` is scratch space
	uint64 SearchKey(const FSpot& spot) const
	{
		return (static_cast<uint64>(spot.layer) << 32) |
			(static_cast<uint64>(spot.y) * GetWidth() + static_cast<uint64>(spot.x));
	}
	// Dijkstra over unit origins; stops early at `goal`.
	void Search(const FUnitRecord& unit, const FMoveRules& rules, float maxCost, const FSpot* goal,
	            std::unordered_map<uint64, FSearchNode>& nodes) const;
	// The path search asks these millions of times, so they work on a caller's buffer instead of copying records.
	static void CellsAt(const FUnitRecord& unit, const FSpot& origin, std::vector<FSpot>& out);
	bool FitsCells(uint32 unitId, float height, const std::vector<FSpot>& cells) const;
	std::vector<FSpot> SightBlockers(const FSpot& from, const FSpot& to, float eyeHeight, float targetHeight,
	                                 bool firstOnly) const;

	// Takes the movers off the map and puts them on their destinations; reports what does not fit.
	std::vector<FMoveConflict> PlaceMoves(const std::vector<FMoveOrder>& orders);
	void Publish(EBattlefieldChange type, uint32 id, const FSpot& spot) const;
	void Notify(const FBattlefieldChange& change) const;
	void ApplyTerrain(const FSpot& spot, const FTerrainType& type);

	std::unique_ptr<FState> mState;
	std::unique_ptr<FState> mInitial;
	std::map<int32, FListener> mListeners;
	int32 mNextListener = 1;
	int32 mTransactionDepth = 0;
	mutable std::vector<FBattlefieldChange> mPending; // notices held by an open transaction
};
