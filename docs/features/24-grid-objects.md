# 24 Grid objects and footprints

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirements 5, 7, 8, 9 and 10. Depends on
[18](18-grid-bugfixes.md). Size L. Decision D1 (recommended): generic objects with footprints and flags; the DLL never
knows what a sofa or a crate is. This is the foundation for 25, 26, 27, 32, 33 and 34.

## Model

```plantuml
@startuml
title Grid objects
class FGrid {
  +CanPlaceObject(def, origin, rotation) : EPlaceResult
  +PlaceObject(def, origin, rotation) : FObjectId
  +MoveObject(id, origin, rotation) : bool
  +RemoveObject(id) : bool
  +GetObjectAt(coord) : FObjectId
  +GetOccupancy(coord) : EOccupancy
}
class FGridObjectDef {
  footprint : vector<FGridCoordinate>
  flags : blocksMove, blocksSight
  collisionLayer : uint32
  collidesWith : uint32
  extraCost : int8
}
class FGridObject {
  id : FObjectId
  def
  origin
  rotation : 0/90/180/270
  tiles : vector<FGridCoordinate>
}
FGrid "1" o-- "*" FGridObject
FGridObject --> FGridObjectDef
@enduml
```

* **Footprint**: offsets from the object's origin, at rotation 0. Rotation turns the offsets by 90° steps around the
  origin.
* **Occupancy** of a tile (`EOccupancy`): `Empty`, `Unit`, `BlockingObject`, `PassableObject` (a rug, a low plant:
  occupied but walkable, the "partly occupied" case), `UnitOnPassableObject`.
* **Collision rule**: two things may share a tile when `(a.collidesWith & b.collisionLayer) == 0` in both directions.
  Units have a layer too (default: collide with everything that blocks movement).
* **Effects on queries**: `blocksMove` objects block paths like a wall; `extraCost` adds to the tile weight while the
  object stands there; `blocksSight` objects block line of fire. The tile's own weight, tag and sight flag are never
  overwritten, so removing the object restores the tile exactly.

## Phases

### Phase 1 — single-tile objects (requirement 7)
* `FGridObjectDef` with a one-tile footprint; `PlaceObject`, `RemoveObject`, `GetObjectAt`, `GetOccupancy`.
* Tests (`Objects.*`): `PlaceAndRemove`, `RefusedOnWall`, `RefusedOnUnit`, `RefusedOutside`, `RemoveRestoresTile`,
  `IdsAreUnique`, `GetObjectAtEmpty`.

### Phase 2 — queries respect objects (requirements 5, 14)
* Pathing, distance, reachable area, line of sight and line of fire read object flags and `extraCost`.
* Tests: `BlockingObjectBlocksPath`, `PassableObjectAddsCost`, `SightObjectBlocksFire`, `OccupancyStates`
  (all five `EOccupancy` values), `UnitOnPassableObject`.

### Phase 3 — multi-tile footprints (requirement 8)
* Any footprint shape; placement is all-or-nothing.
* Tests: `TwoByTwoOccupiesFour`, `LShape`, `PartlyOutsideRefused`, `OverlapRefusedNothingChanged`,
  `RemoveFreesAllTiles`.

### Phase 4 — rotation (requirement 9)
* `rotation` on place and move; `RotateObject(id, rotation)` checks the new tiles first.
* Tests: `RotateEachQuarter` (1×3 bar: tiles for 0/90/180/270), `RotateBlockedKeepsOld`, `FourRotationsBackToStart`,
  `LShapeRotation`.

### Phase 5 — move and collision rules (requirement 10)
* `MoveObject(id, origin, rotation)`; may overlap its own old tiles. Collision layers and masks.
* Tests: `MoveOntoOwnTiles`, `MoveBlockedKeepsOld`, `LayersMayShare` (rug + unit), `LayersMayNotShare` (crate + unit),
  `RuleIsSymmetric`, `CanPlaceReportsReason` (`Outside`, `Wall`, `Unit`, `Object`).

### Phase 6 — Battlefield and Lua access
* `FBattleController` / `bf` bindings to place and remove objects (game asks for it); the state codec records them
  (full save/load in [33](33-grid-serialization.md)).
* Tests in `BattlefieldTests`: `ObjectBlocksUnitMove`, `ObjectSurvivesHistoryRestore`.

## Docs to update
`docs/architecture.md` (new classes), `docs/gameplay-rules.md` (what blocks what), `docs/testing.md`, roadmap status,
and from phase 6 the Lua manual chapter on maps in `BattlefieldGame/docs/lua`.

## Risks
* Memory: each tile gains an object id (4 bytes). Fine up to 1024×1024; measure in [34](34-grid-benchmark.md).
* Order of effects (tile weight + object cost + unit) must match in BFS, A*, regions and areas: one helper decides
  "can enter tile" and "cost to enter tile", and every search uses it.
