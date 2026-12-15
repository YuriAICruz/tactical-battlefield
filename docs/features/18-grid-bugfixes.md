# 18 Grid bug fixes

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Prerequisite for 20, 21, 24, 28 and 32 (they place, remove and
scan a lot). Depends on nothing. Size S.

## The bugs

| # | Where | What goes wrong |
|---|---|---|
| B1 | `FGrid::MoveUnitToTile` (`Grid.cpp`, the old-tile `assert`) | A unit removed with `RemoveUnitFromTile` (or placed record-only by `RestoreUnitPosition(…, false)`) keeps its record but not its tile. Placing it again trips the assert in Debug and returns `false` in Release. |
| B2 | `FGrid::RemoveUnitFromTile` | An unknown unit gives position (-1, -1), which goes to `GetTile` unchecked: assert in Debug, out-of-range read in Release. |
| B3 | `FGrid::GetUnitsOnArea` | A coordinate outside the grid goes to `GetTile` unchecked (same as B2). |
| B4 | `RunWeightedSearch` | The open-set priority is cast to `uint16` and `mGCost` is `uint16`: on very large grids costs above 65535 wrap and the search order is wrong. `GetWeightedDistance` also caps the search at `INT16_MAX`. |

## Phases

### Phase 1 — B1: placing a unit again
* Change: when the record exists but its tile does not point back at the unit, skip the old-tile release instead of
  failing (the record is just updated). Remove the assert.
* Tests (`Units.*`): `RemoveThenPlaceAgain`, `RecordOnlyThenPlace`, `RestoreThenMove`.
* Done when the tests pass in Debug and Release.

### Phase 2 — B2 and B3: out-of-grid input
* Change: `RemoveUnitFromTile` returns early (and logs once) when the unit has no valid position;
  `GetUnitsOnArea` skips coordinates outside the grid.
* Tests: `Units.RemoveUnknownUnitIsSafe`, `Units.UnitsOnAreaSkipsOutside`.

### Phase 3 — B4: large weighted searches
* Change: `mGCost` and the queue priority become `uint32`; `GetWeightedDistance` searches up to the real maximum.
* Tests: `WeightedDistance.LongCorridor` (a 65535×2 serpentine with a cost above 65535 gives the exact value),
  `WeightedPath.LargeGridOrder` (A* still returns the optimal cost).
* Risk: memory per tile grows by 2 bytes; note it in `docs/architecture.md`.

## Docs to update
`docs/architecture.md` (`FGrid` row: removal and record rules), `docs/testing.md`, the roadmap status. Lua manual: only
if the game relied on the old failure (check `BattlefieldGame` for `RemoveUnitFromTile` users).
