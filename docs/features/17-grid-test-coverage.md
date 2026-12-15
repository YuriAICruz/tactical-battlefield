# 17 Grid test coverage for supported features

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirements 1–3, 13–15, 17–20, 22 and 27 as far as
`Grid.dll` supports them today. Depends on nothing. Size M. No code change in `Grid/`: tests only. A test that fails
is a finding: stop, report it, and fix it in [18](18-grid-bugfixes.md) or a new task, never by weakening the test.

## Phases

```plantuml
@startuml
title 17 phases
start
:Phase 1 — conversion and dimensions;
:Phase 2 — paths, costs and dynamic changes;
:Phase 3 — reachability, movement range and sight;
:Phase 4 — validate (break features, tests must fail);
stop
@enduml
```

### Phase 1 — conversion and dimensions (items 1–3)
New file `GridTests/Private/Tests/ConversionTests.cpp`.

| Test | Checks |
|---|---|
| `Conversion.WorldGridIndexChain` | for every tile of a 7×5 grid: world → grid → `TryGetIndex` gives `y * width + x` |
| `Conversion.BoundaryGoesToHigherCell` | `WorldToGrid(100.0)` = 1, `99.999` = 0, `0.0` = 0, `-100.0` = -1 (tile size 100) |
| `Conversion.BoundaryWithOffset` | the same with offset (30, 70) |
| `Conversion.CenteredBoundary` | `WorldCenteredToGrid` on the exact edges of a centred 6×4 grid |
| `Dimensions.Strips` | 1×N and N×1: neighbours, path end to end, visible tiles |
| `Dimensions.LargeSquare` | 256×256: corner-to-corner BFS and A* path of length 510 |
| `Dimensions.WidestRow` | 65535×1: valid ends, distance 65534 |

### Phase 2 — paths, costs and dynamic changes (items 13–15, 18, 27)
Added to `PathTests.cpp` and a new `DynamicTests.cpp`.

| Test | Checks |
|---|---|
| `Path.AllPairsOpenGrid` | every pair of an open 8×8 grid: a path exists, is continuous and has Manhattan length |
| `Path.DeadEndTrap` | a U-shaped wall around the straight line: the path goes around, never into the pocket |
| `Path.MixedObstacles` | walls, heavy terrain and units together: A* cost equals the hand-computed minimum |
| `Costs.CheaperLongerRouteWins` | a 3-tile detour of weight 0 beats one tile of weight 5 |
| `Costs.MaxWeight` | weight 127 costs 128 to enter; no overflow on a row of 127s |
| `Dynamic.WallOnPathReroutes` | place a wall on a found path: the next path avoids it; remove it: old length back |
| `Dynamic.UnitOnPathReroutes` | a unit moving onto the path forces a new route; moving away frees it |
| `Dynamic.DestructionOpensEverything` | removing a wall and its sight flag opens path, line of fire and visible tiles |

### Phase 3 — reachability, movement range and sight (items 17, 19, 20, 22)
New file `ReachabilityTests.cpp`, plus `SightTests.cpp`.

| Test | Checks |
|---|---|
| `Reachability.DisconnectedRegions` | a full wall splits the grid: every pair across gives `-1` |
| `Reachability.WalledInStart` | reachable area of a walled-in tile is the tile alone |
| `Reachability.BlockedDestination` | wall or unit on the destination: `-1`, empty path |
| `MovementPoints.ZeroBudget` | budget 0 gives the start only |
| `MovementPoints.TerrainShrinksRange` | a band of weight 2 cuts the reachable area by the expected count |
| `RangeView.MatchesDistance` | 10 random 10×10 maps: a tile is in the area exactly when its weighted distance fits the budget |
| `LineOfSight.BetweenUnits` | two units with a third in between: blocked only with `checkBlockedTiles` |
| `LineOfSight.RandomMapsSymmetric` | 20 random maps: `HasLineOfSight(a, b) == HasLineOfSight(b, a)`. **May fail**: Bresenham is not always symmetric. If it fails, open a task to make it symmetric (same approach as `HasLineOfFire`). |

### Phase 4 — validate
Break one feature at a time in `Grid.cpp` (ally pass-through, step budget, weight cost, wall check in sight), run
`GridTestRunner`, record which tests fail, then restore and show `git diff` is empty. Report the evidence.

## Docs to update
`docs/testing.md` (suite table and counts), this page's status, and the status table of [16](16-grid-roadmap.md).
No Lua manual change: nothing a player sees changes.
