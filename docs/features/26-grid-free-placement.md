# 26 Free placement helper

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 11 (objects between cells, no snapping) as
far as a tile grid can. Depends on [24](24-grid-objects.md). Size S.

The grid stays tile-based. A freely placed object keeps its exact world position and rotation **on the client**; the
grid only needs to know which tiles it covers, so pathing, sight and collision still work.

## API (proposed)

| Call | Meaning |
|---|---|
| `void FGridMath::WorldBoxToTiles(center, halfSize, angleDegrees, tileSize, offset, ECoverRule rule, tiles)` | Tiles covered by a rotated rectangle in world space. |
| `ECoverRule` | `AnyOverlap` (a tile counts if the box touches its inside) or `CenterInside` (only tiles whose centre is inside). |
| `FObjectId FGrid::PlaceFreeObject(def, tiles)` | Places an object whose footprint is the given absolute tiles (no grid rotation). |

## Phases

### Phase 1 — box to tiles
* Separating-axis test of the rotated box against each candidate tile square, exact for both rules.
* Tests (`FreePlacement.*`): `AlignedBoxOnTile`, `BoxStraddlesFour`, `Rotated45`, `TouchingEdgeIsNotOverlap`,
  `CenterRule`, `TinyBoxInsideOneTile`.

### Phase 2 — place by tiles
* `PlaceFreeObject` reuses the all-or-nothing placement of [24](24-grid-objects.md).
* Tests: `PlaceFreeBlocksPath`, `PlaceFreeRefusedOnOverlap`, `RemoveFreeRestores`.

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status.
