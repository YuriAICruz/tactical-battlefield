# 37 Battlefield spatial and terrain roadmap

Status: **implemented (13 phases); open points in [questions](37-questions.md)**. Builds on the [Grid roadmap](16-grid-roadmap.md) (tasks 19 to 34).

Ids: `B` = battlefield list (1 to 60), `G` = grid height list (1 to 30), `C` = construction list (31 to 90).

## Already covered (no new work)

| Id | Where it is today |
|---|---|
| B7 B8 B9 | tile tags per cell (`TileTag*` tests) |
| B11 B12 | `SetTile`, `SetTileWeight`, `SetTileTag`; no cached references to fix |
| B16 B17 B18 | spawn, move, withdraw, death |
| B23 | `ETeams` |
| B36 | `GetWeightedNeighbours` |
| B40 | `IsValid` and bounds tests |
| B41 | `HasLineOfSight`, `HasLineOfFire` |
| B48 B49 | searches read the live grid, so there is no graph to synchronize |

## Partly covered (only the gap is built)

| Id | Exists | Gap | Phase |
|---|---|---|---|
| B1 B2 | controller takes a grid | battlefield object that owns and checks all spatial data | 1 |
| B3 | Lua loads maps | one config struct with terrain, heights, objects, zones | 1 |
| B5 | `ClearUnits` | full reset to the initial state | 1 |
| B6 | grid copy (`CopyIsIndependent`), history restore | independent battlefield clone | 1 |
| B10 | weight, tag, sight flag | terrain property table (concealment, environment) | 1 |
| B24 B25 | `GetUnitAt`, `GetUnitsOnArea` | region and layer queries, consistency check | 1 |
| B33 | 4 directions | 8 directions, configurable | 1 |
| B35 | Manhattan | Chebyshev, Euclidean | 1 |
| B37 | diamond area | radius, rectangle, line, cone ([21](21-grid-area-shapes.md)) | 1 |
| B38 | `FindNearestUnit` | the N nearest, from any position | 1 |
| B55 | unit callbacks | terrain, object and zone notices ([22](22-grid-change-notices.md)) | 1 |
| B46 B47 | one live grid | tests with heights and objects | 3, 4 |
| B50 | unit position | footprint and movement limits | 4 |
| B42 | `GetTilesOnLine` | list of what blocks the line | 5 |
| B58 B59 | `FBattleStateCodec` | layers, zones, heights, objects | 12 |
| G14 | `FGridMath` (flat) | height in world coordinates | 3 |

## New work, by phase

| Phase | Content | Ids | Depends on | Size |
|---|---|---|---|---|
| 1 | Battlefield core and queries | B34 B39, gaps above | none | L |
| 2 | Deployment and restricted zones | B26 B27 B28 B29 B30 B31 B32 | 1 | M |
| 3 | Height map and elevation queries | B45 G1 G2 G3 G4 G5 G6 G7 G8 G12 G13 G15 G18 G19 G20 G21 G24 G30 | 1 | L |
| 4 | Objects, footprints, rotation ([24](24-grid-objects.md)) | B13 B14 B15 B19 B20 B21 G16 G17 G29 | 3 | L |
| 5 | Edge walls and cover ([28](28-grid-edge-walls.md), [29](29-grid-cover.md)) | B43 B44 G25 | 3, 4 | L |
| 6 | Layers and surfaces ([31](31-grid-floors.md)) | B4 B22 G22 G23 | 3 | L |
| 7 | Reservations, transactions, threads ([23](23-grid-thread-safety.md), [27](27-grid-multi-agent.md)) | B51 B52 B53 B54 B56 B57 | 4 | L |
| 8 | Terrain editing: brush, tools, preview, undo | G9 G10 G11 C32 C33 C34 C35 C36 C37 C38 C39 C40 C41 C42 C43 C44 C45 C66 | 3 | L |
| 9 | Landforms: hills, valleys, ridges, cliffs | C46 C47 C48 C49 C50 C51 C52 C53 C54 C55 C56 C57 C58 C59 C60 C61 C62 C63 C64 C65 | 8 | L |
| 10 | Objects and walls on terrain | C67 C68 C69 C70 C71 C72 C73 C74 C75 | 4, 5, 8 | M |
| 11 | Foundations, stairs, ramps, buildings | C76 C77 C78 C79 C80 C81 C82 C83 C84 C85 C86 C87 C88 C89 | 6, 10 | L |
| 12 | Save and load ([33](33-grid-serialization.md)) | G26 G27 C90 | 11 | M |
| 13 | Benchmarks | B60 G28 | 12 | M |

**Not in the DLL:** C31 (the build/buy screen) belongs to `BattlefieldGame` or `BattlefieldEngine`. The same applies to
drawing the preview of C42 and the meshes behind C71 and C74: the DLL returns the data.

## Design

```plantuml
@startuml
title Where the new code lives
package "Grid.dll (geometry, no game rules)" {
  class FGrid
  class FHeightMap
  class FGridObjects
  class FLayeredGrid
  class FTerrainEditSession
}
package "Battlefield.dll" {
  class FBattlefield <<new>>
  class FDeploymentZones <<new>>
  class FBattleController
}
FLayeredGrid *-- FGrid
FGrid *-- FHeightMap
FGrid *-- FGridObjects
FTerrainEditSession --> FHeightMap
FBattlefield *-- FLayeredGrid
FBattlefield *-- FDeploymentZones
FBattleController --> FBattlefield
@enduml
```

Existing APIs keep their behaviour: a flat map with no objects, walls or zones works as today.

## Decisions to confirm

| # | Decision | Recommended | Why | Affects |
|---|---|---|---|---|
| D5 | Where heights are stored | On cell **corners**, `(w+1) x (h+1)`; a cell height is derived | neighbours share corners, so borders always match; slopes, hills and interpolation come naturally. Replaces the per-tile `int8` of [30](30-grid-elevation.md) | 3, 8 to 11 |
| D6 | Height precision | `int16` with a grid-wide step size; interpolated results are `float` | fractions without rounding drift in saves and hashes | 3 |
| D7 | Battlefield layer | New `FBattlefield` class; `FBattleController` moves to it step by step | keeps combat rules out of spatial code | 1 |
| D8 | Construction system | Logic and data in the DLL, screens in the game | the DLL stays generic | 8 to 11 |

D1 to D4 of the [Grid roadmap](16-grid-roadmap.md) stay as they are.

## Rules for every phase

* One branch per phase, reviewed before the next one starts.
* Every id in the phase gets at least one test: `GridTests` for Grid code, `BattlefieldTests` for Battlefield code.
* `GridTestRunner`, `BattlefieldTestRunner` and `GridStandaloneTests` pass with no new warnings.
* Docs change with the code. The Lua manual changes when Lua or a player can see the feature.
* Changing an existing test needs a yes first. The one likely case is a hash or save format change in phase 12.
* Each phase gets its own detailed task page (API and test names) before coding.

## Risks

* About 140 items: this is many weeks of work. Stop after any phase and the DLL still works.
* All searches must share one "can step, and at what cost" rule before heights, objects and walls pile up (phase 3).
* Corner heights make true vertical walls a matter of edges (phase 5) or layers (phase 6), not of the height map.
* Undo history and height maps cost memory on large maps; measure in phase 13.
