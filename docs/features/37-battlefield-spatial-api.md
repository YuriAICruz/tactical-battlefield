# 37 Battlefield spatial API

> [!WARNING]
> **Layers live inside `FBattlefield`, one `FGrid` per layer. This may hurt path-search performance in the future.**
> Path search walks layers through links, keeps its own search over several grids and cannot use `FGrid`'s path
> finding. If maps get many layers or long paths get slow, revisit this: a layered grid in Grid.dll is the
> alternative that was not taken (question Q27).

What the [roadmap](37-battlefield-spatial-roadmap.md) built. `FBattlefield` (Battlefield.dll,
`Spatial/Battlefield.h`) holds terrain and units as plain data addressed by ids: a copy is an independent
battlefield. It carries no combat rules and `FBattleController` does not use it yet.
Tests: `Hellmarch.Spatial.*`, named after the requirement ids.

```plantuml
@startuml
title FBattlefield
class FBattlefield {
  +Load(config, out, error)
  +Reset() / MarkInitialState()
  +SetTerrain() / DefineTerrain()
  +RegisterUnit() / MoveUnit() / RemoveUnit()
  +GetRegion() / GetNearestUnits()
  +Subscribe()
}
class FGridShapes
FBattlefield *-- "1..*" FGrid : terrain per layer
FBattlefield ..> FGridShapes
@enduml
```

## Core and queries (phase 1)

| Topic | Calls |
|---|---|
| Build | `FBattlefield(grid)`, `Load(config)` (all or nothing) |
| Check | `IsValid`, `Validate(problems)` |
| Reset and clone | `MarkInitialState`, `Reset`, copy constructor (listeners are not copied) |
| Terrain | `DefineTerrain` (weight, sight, concealment, environment), `SetTerrain`, `GetTerrain`; the grid tag holds the terrain id |
| Units | `RegisterUnit`, `MoveUnit`, `RemoveUnit`, `GetUnitAt`, `CanOccupy` |
| Queries | `GetNeighbours` (4 or 8), `GetRegion`, `GetArea`, `GetUnitsInRadius`, `GetNearestUnits`, `GetUnitDistance`, `AreAdjacent`, `AreAligned`, `Overlaps` |
| Shapes (Grid.dll) | `FGridShapes`: distance (Manhattan, Chebyshev, Euclidean), radius, rectangle, line, cone |
| Notices | `Subscribe` / `Unsubscribe`; listeners must not change the battlefield |

## Deployment zones and restricted areas (phase 2)

| Topic | Calls |
|---|---|
| Zones | `AddZone` (teams, layer, cells), `RemoveZone`, `GetZonesAt`, `GetZonesOfTeam`; cells must be inside |
| Overlap | `SetZoneOverlapRule`: `Allow` (default), `RejectDifferentTeams`, `Reject`; `GetZoneOverlap` |
| Restricted | `AddRestriction`: `blocksDeployment` or `blocksPosition` (nothing may stand there) |
| Deploy | `CheckDeployment` says why not; `Deploy` registers; `GetZoneOccupancy` lists free and occupied cells |

## Heights (phase 3)

`FHeightMap` (Grid.dll) stores whole steps on the cell **corners**, so neighbours always agree on their border. A cell
is flat when its corners are equal; its height is their mean. Two touching flat cells of different height need a
sloped cell between them.

| Topic | Calls |
|---|---|
| Edit | `SetCorner`, `SetCellSteps`, `SetRegion`, `RaiseRegion`, `StitchEast` / `StitchSouth` |
| Read | `GetCellHeight`, `Sample` (bilinear), `ToElevationMap`, `CellToWorld`, `FindCellsBetween` |
| Slopes | `GetSlopeBetween`, `GetCellSlope`, `GetGradient`, `FindSteepCells` |
| Battlefield | `SetHeights`, `GetElevation`, `GetElevationDelta`, `GetUnitElevationDelta` |
| Movement | `FMoveRules` (adjacency, step up, drop, slope, climb cost): `CanStep`, `FindPath`, `GetReachable` |
| Sight | `HasLineOfSight` and `GetSightBlockers` with eye and target heights; `FTerrainType::sightHeight` |

On a flat map `HasLineOfSight` gives the same answer as `FGrid::HasLineOfFire`.

## Objects, footprints and rotation (phase 4)

| Topic | Calls |
|---|---|
| Objects | `AddObject`, `MoveObject`, `RemoveObject`, `GetObjectsAt`; `FEnvironmentObject` has a free `kind` |
| Heights | every thing takes `[bottom, top)` above the ground; `GetOccupants`, `Collides` |
| Effects | `blocksMove` stops solid things, `extraCost` slows, `blocksSight` hides |
| Units | footprint of any shape, `height`, `RotateUnit` in quarter turns; one unit per cell per layer |
| Navigation | `SetMoveRules`, then `FindPath(id, goal, out)` |

## Edge walls and cover (phase 5)

| Edge | Movement | Sight | Cover |
|---|---|---|---|
| `Wall`, `DoorClosed` | blocked | blocked | full |
| `Window`, `Low` | blocked | open | half |
| `DoorOpen`, `Open` | open | open | none |

`SetEdge`, `GetEdge`, `SetDoorOpen`. Cover: `GetCellCover`, `GetSideCover`, `GetCover(target, attacker)`,
`GetUnitCover`, `GetUnitFacingCover` (front, right, back, left; rotation 0 faces East).
Terrain and objects carry a `cover` value; ground 1 unit higher next door is half cover, 2 is full. An attacker at
least 1 unit above the top of a source lowers it by one level. The side facing the attacker is the one they are
mostly on (both, on an exact diagonal). The target's own cell cover counts from every side; an adjacent attacker's
cell never covers the target.

## Layers (phase 6)

Layer 0 is the ground. `AddLayer` adds a platform, rooftop or underground layer with its own base height and floor
cells; `SetSurface` changes the floor, `GetSurfacesAt(x, y)` lists every floor lowest first. Links (`AddLink`, one way
or two) are stairs, ladders or holes used by `CanStep`, `FindPath` and `GetReachable`. A link ignores edges and height
rules and costs its own price plus the ground weight where the unit arrives. Sight stays inside one layer and passes
over holes in a floor.

## Reservations, moves, transactions, threads (phase 7)

- `Reserve(unit, cells)`, `Release`, `GetReservation`: held cells stop other units and blocking objects.
- `CheckMoves(orders)` names every conflict; `ApplyMoves` does all moves or none. Following is allowed, swapping and
  crossing are not.
- `Transact(edits)`: changes are undone when `edits` returns false or throws; notices arrive after success.
- `FSharedBattlefield` (`Spatial/SharedBattlefield.h`): `Read`, `Write` (a transaction), `Snapshot`.

A transaction and `CheckMoves` copy the whole state, so their cost grows with the map.

## Terrain editing (phase 8)

`FTerrainEditSession` (Grid.dll, `Core/TerrainEdit.h`) edits a copy of an `FHeightMap`: the preview. Tools:
`SetCells`, `Raise` (negative lowers), `Flatten`, `Smooth` (`Average`, `Weighted`, `Median`), `Level` (through two or
more points), `Brush` (shape, radius, steps, strength, falloff). `Cancel` drops the edit; `FBattlefield::CommitTerrain`
applies it, and `UndoTerrain` / `RedoTerrain` walk an `FTerrainHistory` (last 100 commits). After an undo or any
other height change, start a new session.

Cells share corners, so editing a cell tilts its neighbours. `EEditBoundary::Locked` changes only corners whose cells
are all selected, so nothing outside the selection moves (a single cell then has no such corner).

## Landforms (phase 9)

`FLandscape` (Grid.dll, `Core/Landforms.h`) keeps a base height map and a list of `FLandform`s; `Compose()` gives the
result, which `FBattlefield::SetHeights` puts on the map. The base never changes.

| Field | Meaning |
|---|---|
| `shape` | `Ellipse`, `Rectangle`, `Polygon` (custom), `Ridge` (a line), `Stamp` (fixed values) |
| `height` | above 0 a hill or ridge, below 0 a valley or basin |
| `profile`, `plateau` | how the side falls (`Cone`, `Smooth`, `Dome`, `Cliff`) and how wide the flat top is |
| `peakX`, `peakY` | the top, anywhere inside the outline |
| `rotation` | degrees |

`Add`, `Update`, `MoveTo`, `Rotate`, `Remove`, `Merge`, `Split`. Overlaps follow `SetCombine`: `Add`, `Strongest` or
`Latest`. `Merge` and `Split` turn landforms into stamps: they still move and scale, turn by quarter turns, and lose
their outline. Under `Latest` only neighbours in the order added can merge.

## Objects and walls on uneven ground (phase 10)

- Objects stand on the ground and follow it. `maxSlope` limits where they may stand (0 = flat only), `alignToSurface`
  tilts them; `GetObjectPose` gives height and up direction. `FindFlatAreas` finds free level ground.
- `CheckTerrain` lists what new heights would break; `CommitTerrain`, `UndoTerrain` and `RedoTerrain` refuse them.
  `SetHeights` does not check.
- `AddWall` builds a connected run of cell sides; `GetWallGeometry` returns each piece's feet and top on the current
  ground, with a top that follows, is level or is stepped. Sides of a wall can become doors or windows.

## Foundations, ramps, buildings (phase 11)

- `AddFoundation`: `Keep` leaves the ground, `Level` flattens it to the top, `LevelAndBlend` also eases the ground
  around. `SetFoundationElevation`, `GetFoundationInfo`, `SuggestFoundationElevation`.
- `AddRamp`: a ramp or stairs with a slope limit; adds a link. `CheckRamp` gives rise, run, slope and step count.
- `AddBuilding`: a levelled ground floor plus one layer per storey. Moving its foundation moves the storeys and all
  that stands on them. `GetRoom` returns the cells enclosed by walls, doors and windows.
- `CheckTerrain` also reports broken or buried foundations and ramps made too steep.
- Foundations remember the ground they changed: moving one rebuilds from it and `RemoveFoundation` puts it back.
- `RemoveBuilding` demolishes a building once its upper floors are empty. Layer numbers do not change; emptied
  layers are reused by the next `AddLayer`.

## Save and load (phase 12)

- `FBattlefieldCodec::Save` / `Load` (`Spatial/BattlefieldCodec.h`): the whole state. A loaded battlefield resets to
  what was loaded; listeners are not kept.
- `FTerrainCodec` (Grid.dll): height maps, landscapes and undo history.
- Both formats carry a version and a checksum. Damaged bytes and broken references are refused; the target is left
  unchanged.

## Performance (phase 13)

Run the `Benchmark` tests with `--filter Benchmark` in a Release build. One run on the development machine:

| Case | Time each |
|---|---|
| Units in radius 10 (400 units, 200x200) | 17 us |
| Line of sight across the map | 0.16 ms |
| Zones at a cell (200 zones) | 0.8 us |
| Reachable cells, budget 12 | 0.16 ms (was 0.48) |
| **Path across the map** | **20 ms** (was 62) |
| Move a unit | 0.6 us |
| Flat 8x8 areas, whole map | 5 ms (was 138) |
| Copy / save / load (4000 objects) | 3.7 / 3.1 / 17 ms |
| Commit a 16-cell edit, 1024x1024 | 4.7 ms |
| Compose 50 landforms, 256x256 | 1.3 ms (was 67) |
| Save / load 1024x1024 heights | 10 / 4.9 ms |

A path across a 200x200 map is still too slow to ask for every frame: ask once and keep the answer.

Plans for later: [running the battle on the field](37-controller-wiring-plan.md) and
[sight between floors](37-sight-between-floors-plan.md).
