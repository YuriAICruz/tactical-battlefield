# 33 Grid save and load

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirement 28 (grid state, object positions,
rotations, elevations and character locations through serialization). Depends on [24](24-grid-objects.md),
[28](28-grid-edge-walls.md) and [30](30-grid-elevation.md) for the full format; phase 1 can start earlier. Size M.

Today `FBattleStateCodec` (Battlefield) writes the grid size, tile weights, tags and sight flags, and unit positions.
`Grid.dll` cannot save itself. This task gives Grid its own versioned format and lets the codec reuse it.

## Format

```plantuml
@startuml
title Grid blob (version 1)
rectangle "magic 'GRD1' | version (varint)" as H
rectangle "width, height (varint)" as S
rectangle "per tile: weight, tag, flags, height, edges" as T
rectangle "objects: def id, origin, rotation" as O
rectangle "units: client id, x, y, onTile" as U
H -down-> S
S -down-> T
T -down-> O
O -down-> U
@enduml
```

* Little-endian varints, same helpers style as the Battlefield codec. Sections the reader does not know are skipped by
  length, so older readers can open newer blobs with fewer features.
* Units and object definitions are written by **client id** (`FGridEntity::GetUnitId`, def id); the loader gets a
  resolver callback from id to pointer.

## API (proposed)

| Call | Meaning |
|---|---|
| `void FGrid::Serialize(std::vector<uint8>& blob) const` | Writes the current version. |
| `bool FGrid::Deserialize(const uint8* data, size_t size, FGridResolver& resolver)` | Validates first, then applies; on any error returns `false` and changes nothing. |

## Phases

### Phase 1 — tiles
* Tests (`Save.*`): `RoundTripTiles` (random weights, tags, sight), `SameStateSameBytes`, `TruncatedBlobRefused`,
  `WrongMagicRefused`, `FailedLoadChangesNothing`.

### Phase 2 — units
* Tests: `RoundTripUnits` (on tile and record-only), `UnknownUnitIdRefused`.

### Phase 3 — objects, rotations, edges, heights
* Added as each feature lands.
* Tests: `RoundTripObjectsRotated`, `RoundTripEdgesAndDoors`, `RoundTripHeights`, `OldVersionStillLoads`
  (a stored v1 blob in the test data).

### Phase 4 — Battlefield codec uses it
* `FBattleStateCodec` writes the Grid blob instead of its own tile section; the history hash stays canonical.
* Tests: existing `History.*` tests unchanged and passing (they are the safety net), plus
  `History.GridBlobRoundTrip`.

## Docs to update
`docs/architecture.md`, `docs/features/12-battle-state-history.md` (format), `docs/testing.md`, roadmap status; Lua
manual (save files) if the save format visible to the game changes.
