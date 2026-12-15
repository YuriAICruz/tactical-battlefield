# 30 Tile elevation

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 23 (height in visibility, cover and
positioning) on one floor. Several floors are [31](31-grid-floors.md). Depends on nothing. Size M.

## Model

* Each tile gets `height` (`int8`, default 0; one unit = one step of a hill or a crate).
* **Movement**: stepping up costs `max(0, height difference) * climbCost` extra; a step higher than `maxStep` is a
  cliff (blocked). Stepping down is free. Both values are grid settings the client sets.
* **Sight**: a sight-blocking tile stops a line only when it is at least as high as the line at that point; the line
  goes from the eye height of the shooter tile to the target tile (eye = height + 1).
* **Advantage**: the DLL only reports the height difference; the client decides bonuses.

## API (proposed)

| Call | Meaning |
|---|---|
| `void SetTileHeight(x, y, int8 h)` / `int8 GetTileHeight(x, y) const` | Out of the grid: ignored / 0. |
| `void SetClimbRules(int8 maxStep, int8 climbCost)` | Defaults `maxStep = 127`, `climbCost = 0`: no change for existing maps. |
| `int32 GetElevationDelta(from, to) const` | `height(from) - height(to)`. |

## Phases

### Phase 1 — storage and delta
* Tests (`Elevation.*`): `DefaultZero`, `SetGet`, `OutsideIgnored`, `DeltaSign`.

### Phase 2 — movement
* One helper for the cost of a step (used by every search).
* Tests: `DefaultsChangeNothing` (all existing path tests on a map with heights still pass), `ClimbCostAdded`,
  `CliffBlocks`, `DownhillFree`, `PathPrefersRampOverCliff`.

### Phase 3 — sight over heights
* `HasLineOfFire` gains the height check (still exact on integers: compare scaled heights).
* Tests: `HighShooterSeesOverLowWall`, `LowShooterBlocked`, `EqualHeightsUnchanged`, `HeightFireSymmetric` (the rule
  must stay symmetric: use the line between both eyes).

### Phase 4 — Battlefield, codec and Lua
* Codec stores heights; `FBattleQueries::GetElevationDelta(unitA, unitB)`; the resolve hook gets it.
* Tests in `BattlefieldTests`: `HeightsSurviveHistoryRestore`, `ResolveHookGetsHeight`.

## Docs to update
`docs/architecture.md`, `docs/gameplay-rules.md`, `docs/testing.md`, roadmap status; Lua manual (map and combat
chapters) from phase 4.
