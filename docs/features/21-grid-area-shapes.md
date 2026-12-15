# 21 Area-of-effect shapes

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 24 (cells and entities hit by explosions
and other area abilities). Depends on [18](18-grid-bugfixes.md) (safe `GetUnitsOnArea`). Size M.

## API (proposed)

```cpp
enum class EAreaShape : uint8 { Diamond, Square, Line, Cone, Ring };

struct FAreaQuery
{
	EAreaShape shape = EAreaShape::Diamond;
	FGrid::FGridCoordinate origin;
	FGrid::FGridCoordinate direction{1, 0}; // Line and Cone only, one of the 4 directions
	int32 size = 1;                         // radius, length or ring radius
	int32 innerSize = 0;                    // Ring only
	bool blockedBySight = false;            // tiles without line of fire from origin are dropped ("shadow")
	bool includeOrigin = true;
};

void FGrid::GetAreaTiles(const FAreaQuery& query, std::vector<FGridCoordinate>& tiles) const;
```

The hit list of entities is `GetAreaTiles` followed by `GetUnitsOnArea` with a team mask. The DLL does not compute
damage: the client applies its own falloff to the returned tiles.

## Phases

### Phase 1 — Diamond and Square
* Diamond reuses `GetNeighbours`; Square is the Chebyshev box. Clipped at the grid edge, no duplicates.
* Tests (`Area.*`): `DiamondMatchesNeighbours`, `SquareCount`, `ClippedAtCorner`, `ExcludeOrigin`, `SizeZero`.

### Phase 2 — Line and Cone
* Line: `size` tiles from the origin along `direction`. Cone: widens by one tile each side per step (90° cone).
* Tests: `LineLength`, `LineStopsAtEdge`, `ConeRows` (1, 3, 5…), `ConeEachDirection`, `InvalidDirectionIsEmpty`.

### Phase 3 — Ring
* Tiles with `innerSize < distance <= size`.
* Tests: `RingCount`, `RingInnerZeroIsDiamond`.

### Phase 4 — blast shadow
* With `blockedBySight`, keep a tile only when `HasLineOfFire(origin, tile)` (after [28](28-grid-edge-walls.md) also
  edge walls).
* Tests: `PillarCastsShadow`, `ShadowOffKeepsAll`, `UnitsDoNotShadow`.

### Phase 5 — entities in the area
* Tests only: `UnitsInBlastByTeam` (area + `GetUnitsOnArea` with `Invert(team)`), `NoUnitTwice`.

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status, Lua manual chapter on attacks if `bf` exposes the shapes.
