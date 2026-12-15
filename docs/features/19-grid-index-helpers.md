# 19 Index ↔ coordinate helpers

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 1 (cell indices). Depends on nothing.
Size S.

## API (proposed)

| Call | Meaning |
|---|---|
| `bool FGrid::TryGetCoord(size_t index, FGridCoordinate& coord) const` | `index` → `(index % width, index / width)`; `false` when `index >= width * height`. |
| `size_t FGrid::GetTileCount() const` | `width * height`. |
| `static constexpr size_t FGrid::kInvalidIndex` | Returned by a new `TryGetIndexChecked`; `TryGetIndex` keeps returning `0` for compatibility. |

## Phases

### Phase 1 — helpers
* Add the three members above.
* Tests (`Conversion.*`): `IndexToCoordRoundTrip` (every tile of 7×5 and 1×9), `IndexOutOfRange`,
  `TileCountMatchesSize`, `CheckedIndexInvalid`.

### Phase 2 — world ↔ index shortcuts
* Add `FGridMath::WorldToIndex(grid, world, tileSize, offset, index)` and `IndexToWorld(...)`, built on phase 1.
* Tests: `Conversion.WorldIndexRoundTrip` (all tiles, with and without offset), `Conversion.WorldOutsideNoIndex`.

## Docs to update
`docs/architecture.md` (`FGrid` and `FGridMath` rows), `docs/testing.md`, roadmap status.
