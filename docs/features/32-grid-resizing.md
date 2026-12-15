# 32 Grid resizing

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 4 (expand and shrink without corrupting
spatial data). Depends on [18](18-grid-bugfixes.md) and [24](24-grid-objects.md). Size M.

## Rules

* `Resize(newWidth, newHeight, anchor)`; `anchor` says which corner or edge stays fixed (`TopLeft` default,
  `Center`, …). Old tile `(x, y)` moves to `(x + dx, y + dy)`; `dx, dy` come from the anchor.
* New tiles get defaults (weight 0, tag 0, no sight block, height 0, open edges).
* Units and objects whose tiles all stay inside move with their tiles. Anything that would fall off is **removed and
  reported**, never silently cut (a multi-tile object is removed whole).
* Search buffers, regions and the revision ([22](22-grid-change-notices.md)) are updated; edges on the new border keep
  their values.

## API (proposed)

```cpp
struct FResizeResult
{
	std::vector<FGridEntity*> removedUnits;
	std::vector<FObjectId> removedObjects;
	FGridCoordinate shift; // add to old coordinates to get new ones
};
bool FGrid::Resize(uint16 newWidth, uint16 newHeight, EResizeAnchor anchor, FResizeResult& result);
```

`mWidth` and `mHeight` stop being `const`.

## Phases

### Phase 1 — tiles
* Tests (`Resize.*`): `GrowKeepsTiles`, `ShrinkKeepsInsideTiles`, `AnchorCenterShift`, `NewTilesDefault`,
  `SearchWorksAfterResize`, `SameSizeNoChange`, `ZeroSizeAllowed`.

### Phase 2 — units
* Tests: `UnitsMoveWithShift`, `UnitOffEdgeRemovedAndReported`, `RecordsUpdated`, `PathsUseNewPositions`.

### Phase 3 — objects and edges
* Tests: `ObjectInsideKept`, `ObjectHalfOutsideRemovedWhole`, `EdgesKept`, `RevisionBumped`.

### Phase 4 — Battlefield
* Only if the game needs resizing during a battle; history restore must reject states of another size (already does).
* Tests in `BattlefieldTests` if added.

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status.
