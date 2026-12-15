# 22 Grid change notices

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirements 15 and 27 (recalculate after objects are
placed, moved or destroyed). Depends on nothing. Size S.

Queries already read the live grid, so results are always current. What is missing is a cheap way for a client (or a
cache such as [20](20-grid-regions.md)) to know that something changed.

## API (proposed)

| Call | Meaning |
|---|---|
| `uint64 FGrid::GetRevision() const` | Grows by one on every change of a tile (weight, tag, sight, edges, height) or of a unit/object position. |
| `using FGridChangeSink = void (*)(const FGridChange& change, void* user)` | `FGridChange`: kind (tile, unit, object, cleared), coordinate, entity pointer. |
| `void FGrid::SetChangeSink(FGridChangeSink sink, void* user)` | One sink; `nullptr` turns it off. Called after the change is done. |

## Phases

### Phase 1 — revision counter
* Every setter and every unit move, remove, restore and clear bumps the revision. Setting a value equal to the
  current one does not.
* Tests (`Changes.*`): `EachSetterBumps`, `SameValueDoesNotBump`, `QueriesDoNotBump`, `ClearUnitsBumpsOnce`.

### Phase 2 — change sink
* Tests: `SinkGetsTileChange`, `SinkGetsUnitMove` (old and new coordinate), `NullSinkSilent`,
  `SinkMayQueryTheGrid` (the sink can call const queries safely).
* Rule: the sink must not change the grid (documented; a Debug assert catches re-entry).

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status. Lua manual only if the game exposes the notices.
