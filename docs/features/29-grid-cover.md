# 29 Cover detection

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 21 (full cover, partial cover, exposed).
Depends on [28](28-grid-edge-walls.md) (low walls, edges); phases 1–2 work with whole-tile cover before 28. Size M.

## Model

Cover is measured for a **target tile** against an **attacker tile**. Only the target's side facing the attacker counts.

| Source of cover between target and attacker | Level |
|---|---|
| Sight-blocking tile or edge (wall, closed door) | `Full` |
| Tile with a new `coverValue = Half` flag, or a `Low` edge | `Half` |
| Nothing | `None` |

When the attacker is diagonal, both facing sides are checked and the **lower** level wins (the attacker flanks).
The DLL returns the level; the client turns it into hit chance.

## API (proposed)

| Call | Meaning |
|---|---|
| `void FGrid::SetTileCover(x, y, ECover cover)` | `None` (default), `Half`, `Full`. Independent of weight and sight. |
| `ECover FGrid::GetCover(target, attacker) const` | Level as above. `None` when the target and attacker are the same tile or out of the grid. |
| `void FGrid::GetCoverDirections(target, ECover out[4]) const` | Level on each side, for UI shields. |

## Phases

### Phase 1 — whole-tile cover
* Tests (`Cover.*`): `NoCoverIsNone`, `SightBlockerIsFull`, `HalfTileIsHalf`, `CoverOnlyOnFacingSide`, `OutsideIsNone`.

### Phase 2 — flanking
* Tests: `DiagonalTakesLowerSide`, `FlankedFromBehindIsNone`, `SameTileIsNone`, `EveryDirection` (attacker on all 8
  sides of a target with one wall).

### Phase 3 — edges (after 28)
* `Low` edge = half, `Wall`/`DoorClosed` edge = full, `Window` edge = half.
* Tests: `LowEdgeHalf`, `WallEdgeFull`, `OpenDoorNone`, `WindowHalf`.

### Phase 4 — Battlefield and Lua
* `FBattleQueries::GetCover(target unit, attacker unit)`; the attack resolve hook (feature 06) receives the level.
* Tests in `BattlefieldTests`: `ResolveHookGetsCover`.

## Docs to update
`docs/architecture.md`, `docs/gameplay-rules.md`, `docs/testing.md`, roadmap status; Lua manual (combat chapter) from
phase 4.
