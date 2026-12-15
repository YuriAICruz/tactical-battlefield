# 28 Edge walls, doors and windows

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 12 (walls, doors, windows, room
boundaries; stairs are in [31](31-grid-floors.md)). Depends on [18](18-grid-bugfixes.md). Size L.

Today a wall fills a whole tile (`weight = -1`, `blocksSight`). Buildings need thin walls **between** tiles, so a room
keeps all its floor tiles.

## Model

* Each tile stores the state of its **east** and **north** edges; the west and south edges belong to the neighbour.
  This gives one owner per edge, so no edge can disagree with itself.
* An edge has a kind: `Open`, `Wall` (blocks move and sight), `Window` (blocks move, not sight), `DoorClosed`
  (blocks move and sight), `DoorOpen` (blocks nothing), `Low` (blocks move, not sight; for cover in [29](29-grid-cover.md)).
* Edges never change tile weight, tag or sight flag.

## API (proposed)

| Call | Meaning |
|---|---|
| `void FGrid::SetEdge(coord, EDirection side, EEdgeKind kind)` | Any of the four sides; stored on the owning tile. Outside the grid: ignored. |
| `EEdgeKind FGrid::GetEdge(coord, EDirection side) const` | `Open` outside the grid. |
| `bool FGrid::SetDoorOpen(coord, side, bool open)` | `false` if that edge is not a door. |
| `bool FGrid::CanStep(from, to) const` | Adjacent tiles only: tile rules plus the edge between them. |

## Phases

```plantuml
@startuml
title 28 phases
start
:Phase 1 — edge storage;
:Phase 2 — movement (BFS, A*, areas, regions);
:Phase 3 — line of sight and line of fire;
:Phase 4 — doors and windows;
:Phase 5 — rooms;
:Phase 6 — Battlefield, codec and Lua;
stop
@enduml
```

### Phase 1 — edge storage
* Tests (`Edges.*`): `SetGetEachSide`, `SharedEdgeSeenFromBothTiles`, `OutsideIgnored`, `DefaultOpen`.

### Phase 2 — movement
* Every search uses `CanStep` (one helper, also used by regions and areas).
* Tests: `WallBetweenTilesBlocksStep`, `PathGoesAroundThinWall`, `RoomWithOneGap`, `WeightedNeighboursRespectEdges`,
  `OldWholeTileWallsUnchanged`.

### Phase 3 — sight and fire
* `HasLineOfFire` treats a sight-blocking edge as a segment between two corners: blocked when the line crosses it;
  passing exactly through its end corner follows the corner rule of feature 13. `HasLineOfSight` gets the same check.
* Tests: `EdgeBlocksStraightShot`, `EdgeBlocksDiagonalShot`, `GrazingCornerRule`, `WindowLetsShotThrough`,
  `EdgeFireSymmetricRandom` (random maps with edges).

### Phase 4 — doors and windows
* Tests: `ClosedDoorBlocks`, `OpenDoorPasses`, `ToggleChangesPath`, `SetDoorOpenOnWallFails`, `WindowBlocksMove`.

### Phase 5 — rooms (room boundaries)
* `ComputeRooms()`: like regions ([20](20-grid-regions.md)) but doors count as walls, so each room gets an id.
* Tests: `TwoRoomsWithDoor`, `OpenDoorDoesNotMergeRooms`, `OutdoorIsOneRoom`.

### Phase 6 — Battlefield, codec and Lua
* Battlefield state codec stores edges; `bf` bindings to set edges and doors.
* Tests in `BattlefieldTests`: `EdgesSurviveHistoryRestore`, `UnitCannotMoveThroughWall`.

## Docs to update
`docs/architecture.md`, `docs/gameplay-rules.md` (what blocks what), `docs/testing.md`, roadmap status, and the Lua
manual (map chapter, with a new screenshot of a room) from phase 6.

## Risks
Line-of-fire maths gets more complex; keep the exact integer approach of `HasLineOfFire` and add the random-map
symmetry test before changing anything else.
