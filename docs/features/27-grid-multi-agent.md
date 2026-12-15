# 27 Multiple agent navigation

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 16. Depends on [24](24-grid-objects.md)
(collision layers). Size M. Decision D3 (recommended): turn-based reservations, no real-time steering.

## Model

Agents move one after another (turn-based) or in steps of a shared tick. Before moving, an agent reserves the tiles
of its path for the ticks it will use them. Other agents plan around reservations. This prevents two agents from
choosing the same tile and from swapping through each other.

```plantuml
@startuml
title Planning one agent
start
:clear this agent's old reservations;
:search a path that avoids tiles reserved\nby others at the tick of arrival;
if (path found?) then (yes)
  :reserve (tile, tick) for each step;
  :reserve the last tile until released;
else (no)
  :wait one tick (reserve the current tile);
endif
stop
@enduml
```

## API (proposed)

| Call | Meaning |
|---|---|
| `FGridReservations(const FGrid&)` | Separate table (the grid itself stays unchanged). |
| `bool Reserve(entity, coord, tick)` / `void ReleaseAll(entity)` | One entity per `(coord, tick)`. |
| `bool FindPath(entity, start, end, startTick, maxCost, path)` | Space-time A*: a node is `(tile, tick)`; waiting in place is allowed. |
| `bool HasSwapConflict(a, b)` | Two agents exchanging tiles in the same tick. |

## Phases

### Phase 1 — reservation table
* Tests (`Agents.*`): `ReserveFreeTile`, `ReserveTakenTileFails`, `ReleaseAllClears`, `SameEntityMayReReserve`.

### Phase 2 — path around reservations
* Tests: `AvoidsReservedTileAtThatTick`, `UsesTileAfterItIsFree`, `WaitsWhenCorridorBusy`.

### Phase 3 — no swaps, no deadlock
* Swap check in the search; a corridor test with two agents facing each other must end with both at their goals
  (one waits in a side pocket) or a clear `false` when no pocket exists, never an endless loop.
* Tests: `NoSwapThroughEachOther`, `TwoAgentsCorridorWithPocket`, `TwoAgentsNoPocketFailsCleanly`,
  `HundredAgentsRandomGoalsNoConflicts` (every (tile, tick) used once).

### Phase 4 — Battlefield hook
* Optional: AI turn planning in Battlefield / Lua uses the table so units of one team do not block each other.
* Tests in `BattlefieldTests` only if Battlefield calls it.

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status; Lua manual (AI chapter) if `bf` exposes it.
