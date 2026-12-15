# 16 Grid roadmap: tests and new systems for Grid.dll

Status: **planned**. This page maps 30 common grid-system requirements to what `Grid.dll` does today, and splits the
missing parts into tasks 17 to 34. Each task page has its own phases; every phase ends with tests that pass.

## Rules for every grid task

* Public headers live in `Grid/Public`, sources in `Grid/Private`. `Grid.dll` keeps depending on nothing.
* Tests go to `GridTests/Private/Tests` (Grid-only). Battlefield tests change only when a Battlefield API changes.
* The DLL stays generic: no "furniture", "sofa" or "need" in C++. Objects, costs and rules are data the client sends.
* Existing APIs keep their behaviour. A change of behaviour is its own phase, named in the task, with its own tests.
* A phase is done when: code builds without new warnings, `GridTestRunner`, `BattlefieldTestRunner` and
  `GridStandaloneTests` pass, and the docs of that phase are updated (`docs/testing.md`, `docs/architecture.md`,
  this page's status table, and the Lua manual in `BattlefieldGame/docs/lua` when Lua can see the change).

Size: S = under half a day, M = about a day, L = several days (split into the phases of the task page).

## Where each requirement stands

✅ supported today, tests only · 🟡 partly supported · ❌ missing · ⛔ out of scope for the DLL

| # | Requirement | Today | Task |
|---|---|---|---|
| 1 | Coordinate conversion (world, grid, index) | 🟡 world↔grid and coord→index; no index→coord | 17, 19 |
| 2 | Cell boundary detection | ✅ `WorldToGrid` floors | 17 |
| 3 | Variable grid dimensions | ✅ 0×0 to 65535×3 | 17 |
| 4 | Grid resizing | ❌ size is fixed at construction | 32 |
| 5 | Cell occupancy (empty / partial / full) | 🟡 one unit per tile | 24 |
| 6 | Multi-layer grids (floors) | ❌ | 31 |
| 7 | Single-cell object placement | 🟡 units only; walls are weights | 24 |
| 8 | Multi-cell object placement | ❌ | 24 |
| 9 | Object rotation | ❌ | 24, 25 |
| 10 | Collision rules | 🟡 ally pass-through only | 24 |
| 11 | Free (off-grid) placement | ⛔ tile model; helper only | 26 |
| 12 | Walls, doors, windows, stairs | 🟡 whole-tile walls and windows | 28, 31 |
| 13 | Basic pathfinding | ✅ BFS and A* | 17 |
| 14 | Obstacle avoidance | ✅ walls, units, weights | 17 |
| 15 | Dynamic obstacle updates | ✅ no cache, queries see the live grid | 17, 22 |
| 16 | Multiple agent navigation | ❌ | 27 |
| 17 | Reachability / disconnected areas | 🟡 `-1` distance, reachable area | 17, 20 |
| 18 | Variable movement costs | ✅ tile weights | 17 |
| 19 | Movement point calculation | ✅ `GetWeightedNeighbours` budget | 17 |
| 20 | Movement range visualization (data) | ✅ reachable tile list | 17 |
| 21 | Cover detection | 🟡 lean-out and line of fire | 29 |
| 22 | Line of sight | ✅ sight and fire | 17 |
| 23 | Elevation advantage | ❌ | 30 |
| 24 | Area of effect | 🟡 diamond + `GetUnitsOnArea` | 21 |
| 25 | Interaction points | ❌ | 25 |
| 26 | Autonomous character behaviour | ⛔ game AI, stays in Lua; uses 20, 25 | — |
| 27 | Environmental destruction | 🟡 runtime tile changes work; no change notice | 17, 22 |
| 28 | Save and load | 🟡 Battlefield codec saves tiles and units | 33 |
| 29 | Concurrent modifications | ❌ even parallel reads share search buffers | 23 |
| 30 | Large-scale performance | ❌ no benchmark | 34 |

## Tasks

| # | Task | Covers | Depends on | Size |
|---|---|---|---|---|
| 17 | [Grid test coverage for supported features](17-grid-test-coverage.md) | 1–3, 13–15, 17–20, 22, 27 | none | M |
| 18 | [Grid bug fixes](18-grid-bugfixes.md) | prerequisite | none | S |
| 19 | [Index ↔ coordinate helpers](19-grid-index-helpers.md) | 1 | none | S |
| 20 | [Reachability regions](20-grid-regions.md) | 17 | 18 (22 for phase 3) | S |
| 21 | [Area-of-effect shapes](21-grid-area-shapes.md) | 24 | 18 | M |
| 22 | [Grid change notices](22-grid-change-notices.md) | 15, 27 | none | S |
| 23 | [Thread-safe queries](23-grid-thread-safety.md) | 29 | none | M |
| 24 | [Grid objects and footprints](24-grid-objects.md) | 5, 7–10 | 18 | L |
| 25 | [Interaction points](25-grid-interaction-points.md) | 9, 25 | 24 | M |
| 26 | [Free placement helper](26-grid-free-placement.md) | 11 | 24 | S |
| 27 | [Multiple agent navigation](27-grid-multi-agent.md) | 16 | 24 | M |
| 28 | [Edge walls, doors and windows](28-grid-edge-walls.md) | 12 | 18 | L |
| 29 | [Cover detection](29-grid-cover.md) | 21 | 28 | M |
| 30 | [Tile elevation](30-grid-elevation.md) | 23 | none | M |
| 31 | [Multiple floors and stairs](31-grid-floors.md) | 6, 12 | 30 | L |
| 32 | [Grid resizing](32-grid-resizing.md) | 4 | 18, 24 | M |
| 33 | [Grid save and load](33-grid-serialization.md) | 28 | 24, 28, 30 | M |
| 34 | [Benchmark and stress tests](34-grid-benchmark.md) | 30 | 24 | M |

## Order

```plantuml
@startuml
title Grid roadmap order
start
fork
  :17 test coverage;
fork again
  :18 bug fixes;
end fork
fork
  :19 index helpers;
fork again
  :20 regions;
fork again
  :21 area shapes;
fork again
  :22 change notices;
fork again
  :23 thread-safe queries;
fork again
  :30 elevation;
end fork
:24 grid objects (foundation);
fork
  :25 interaction points;
fork again
  :26 free placement;
fork again
  :27 multiple agents;
fork again
  :28 edge walls and doors;
  :29 cover;
end fork
:31 floors and stairs;
:32 resizing;
:33 save and load;
:34 benchmark;
stop
@enduml
```

## Decisions to confirm before the matching task starts

| # | Decision | Recommended default | Affects |
|---|---|---|---|
| D1 | Furniture and life-sim items (5, 7–11, 25, 26) | Generic grid objects with footprints and flags; no furniture concept in C++. Autonomous behaviour (26) stays in Lua. | 24–26 |
| D2 | Multiple floors | A layered wrapper (`FLayeredGrid`) over several `FGrid`s; `FGridCoordinate` keeps x, y only. | 31 |
| D3 | Multiple agents | Turn-based tile reservations, not real-time crowd steering. | 27 |
| D4 | Threads | A per-call search context so read queries run in parallel; writes need the caller's lock. | 23 |

## Out of scope for the DLL

Drawing highlights (the game renders the tile lists), character needs, schedules and preferences, choosing
destinations (Lua AI on the game side), and real-time physics.
