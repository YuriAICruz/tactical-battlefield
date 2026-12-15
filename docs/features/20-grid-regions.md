# 20 Reachability regions

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 17 (inaccessible cells, disconnected areas).
Depends on [18](18-grid-bugfixes.md). Size S.

## API (proposed)

| Call | Meaning |
|---|---|
| `void FGrid::ComputeRegions(ERegionRule rule)` | Flood fill: every walkable tile gets a region id; walls get `kNoRegion`. `rule` says whether units split regions. |
| `int32 FGrid::GetRegion(coord) const` | The id from the last `ComputeRegions`, or `kNoRegion`. |
| `bool FGrid::AreConnected(a, b) const` | Same region, both walkable. |
| `int32 FGrid::GetRegionCount() const` | Number of regions. |

Regions are a cache: any tile or unit change marks them stale ([22](22-grid-change-notices.md) revision), and a stale
query recomputes on demand.

## Phases

### Phase 1 — static regions (walls only)
* Flood fill over `IsWeightBlocked`; 4-connected, same as pathing.
* Tests (`Regions.*`): `OpenGridIsOneRegion`, `WallSplitsInTwo`, `EnclosedPocket`, `WallTileHasNoRegion`,
  `MatchesWeightedDistance` (random maps: `AreConnected` ⇔ distance ≠ -1).

### Phase 2 — units as blockers
* `ERegionRule::UnitsBlock` treats occupied tiles like walls.
* Tests: `UnitClosesGap`, `RuleWallsOnlyIgnoresUnits`.

### Phase 3 — stale cache
* Store the grid revision used; recompute when it changed.
* Tests: `WallAddedSplitsAfterChange`, `WallRemovedJoinsAfterChange`, `NoRecomputeWithoutChange` (count via a test hook).

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status; Lua manual if `bf` exposes it (unreachable-tile hints).
