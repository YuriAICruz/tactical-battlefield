# 31 Multiple floors and stairs

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 6 (floors, vertical positions) and stairs
from 12. Depends on [30](30-grid-elevation.md). Size L. Decision D2 (recommended): a layered wrapper; `FGrid` and
`FGridCoordinate` stay 2D.

## Model

```plantuml
@startuml
title Layered grid
class FLayeredGrid {
  +AddLayer(width, height) : int32
  +GetLayer(index) : FGrid&
  +AddLink(FLayerCoord a, FLayerCoord b, cost, flags)
  +GetPath(FLayerCoord start, FLayerCoord end, maxCost, path) : bool
  +MoveUnit(FLayerCoord, entity) : bool
}
class FLayerCoord {
  layer : int32
  coord : FGridCoordinate
}
class FGridLink {
  a : FLayerCoord
  b : FLayerCoord
  cost : int32
  oneWay : bool
}
FLayeredGrid "1" *-- "*" FGrid : layers
FLayeredGrid "1" *-- "*" FGridLink : stairs, ladders, lifts
@enduml
```

* Each floor is an ordinary `FGrid`, so all 2D queries keep working per floor.
* **Links** connect two tiles on different floors (stairs, ladders, holes) with a cost; they can be one-way.
* A unit stands on exactly one floor. The wrapper keeps a map entity → floor.

## Phases

### Phase 1 — floors and unit placement
* Tests (`Floors.*`): `AddLayers`, `UnitOnOneFloorOnly`, `MoveBetweenFloorsByPlacement`, `FloorsIndependent`.

### Phase 2 — links and pathing
* A* over (floor, tile) nodes; links are extra edges. Heuristic: 2D distance plus the cheapest link cost when floors
  differ (still admissible).
* Tests: `PathUpStairs`, `PathPicksCheaperStairs`, `OneWayLink`, `NoLinkNoPath`, `SameFloorMatchesFGrid`.

### Phase 3 — reach and regions across floors
* Reachable area and regions ([20](20-grid-regions.md)) through links.
* Tests: `AreaCrossesStairs`, `RegionsJoinedByStairs`.

### Phase 4 — sight between floors
* Default: no sight between floors except through tiles marked `open to below` (balconies, holes). Line of fire uses
  heights ([30](30-grid-elevation.md)) with the floor height as base.
* Tests: `FloorBlocksSightByDefault`, `BalconySeesBelow`.

### Phase 5 — Battlefield, codec and Lua
* Large change: the battle controller holds an `FLayeredGrid`. Plan its own design review before starting.
* Tests in `BattlefieldTests` and the Lua suite.

## Docs to update
`docs/architecture.md`, `docs/gameplay-rules.md`, `docs/testing.md`, roadmap status; Lua manual (map chapter) in
phase 5.

## Risks
Phase 5 touches every Battlefield query; keep it last and behind its own plan.
