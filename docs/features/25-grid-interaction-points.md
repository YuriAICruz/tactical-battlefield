# 25 Interaction points

Status: **planned**. Roadmap: [16](16-grid-roadmap.md). Covers requirements 25 and the interaction part of 9. Depends
on [24](24-grid-objects.md). Size M.

An interaction point is a tile where a character must stand to use an object (sit, open, search, operate), plus the
direction it faces. Which action happens there is client data; the DLL only keeps the positions valid.

## API (proposed)

| Call | Meaning |
|---|---|
| `FGridObjectDef::interactionPoints` | List of `{offset, facing, tag}` at rotation 0. `tag` is an opaque client id. |
| `void FGrid::GetInteractionPoints(id, std::vector<FInteractionPoint>& out) const` | Grid positions after rotation, each with `usable` (walkable, inside, not blocked by another object). |
| `bool FGrid::FindNearestInteraction(from, id, FInteractionPoint& point, int32& cost) const` | The usable point with the lowest weighted distance from `from`. |

## Phases

### Phase 1 — points follow the object
* Points rotate and move with the object (same rotation code as footprints).
* Tests (`Interaction.*`): `PointsAtRotationZero`, `PointsRotate` (each quarter, facing rotates too),
  `PointsMoveWithObject`.

### Phase 2 — usable flag
* A point is usable when the tile is inside the grid, walkable, and free of blocking objects and units
  (option: ignore units for planning).
* Tests: `PointOnWallNotUsable`, `PointOutsideNotUsable`, `PointUnderOtherObjectNotUsable`, `UnitOption`.

### Phase 3 — nearest reachable point
* `FindNearestInteraction` runs one weighted search from `from` and picks the cheapest usable point.
* Tests: `NearestByCost` (heavy terrain makes the farther point cheaper), `NoneReachable`, `TieKeepsDefinitionOrder`.

### Phase 4 — Lua access
* `bf` bindings so the game's Lua AI (requirement 26) can choose and walk to points.
* Tests in the game's Lua suite (BattlefieldGame `scripts/tests/`).

## Docs to update
`docs/architecture.md`, `docs/testing.md`, roadmap status; from phase 4 the Lua manual (AI and objects chapters).
