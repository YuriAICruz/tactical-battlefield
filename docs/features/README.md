# Features: engine support for a Fire Emblem-style game

Goal: let a client (see `BattlefieldGame/docs/features`) build a tactics game **without any game design in C++**. The DLL provides generic mechanics and extension points. It must never know what a "sword", "lance" or "level" is. All of that is data and Lua on the game side.

Rules for every task here:
- Public headers live in `Battlefield/Public`, sources in `Battlefield/Private`.
- STL in exported signatures is the existing convention (same compiler and dynamic CRT, see `building.md`).
- Every feature adds tests in `BattlefieldTests/Private/Tests` and updates the docs it touches.
- Keep the default behaviour of existing APIs unless a task says otherwise, so the current sample game keeps working.

## Order and dependencies

Finished features (01 to 08) live in [`finished/`](finished/). Open designs stay in this folder.

| # | Feature | Depends on | Size |
|---|---------|------------|------|
| 01 | [Bug fixes that block the game](finished/01-bugfixes.md) | none | S |
| 02 | [Unit attribute bag](finished/02-unit-attributes.md) | none | S |
| 03 | [Tile tags](finished/03-tile-tags.md) | none | S |
| 04 | [Unit turn state (acted/waited)](finished/04-unit-turn-state.md) | none | S |
| 05 | [Weapon definitions and range bands](finished/05-weapon-definitions.md) | 02 | M |
| 06 | [Attack resolve hook](finished/06-attack-resolve-hook.md) | 05 | M |
| 07 | [Custom action registry](finished/07-action-registry.md) | 04, 05 | M |
| 08 | [Release: tests, docs, install](finished/08-release.md) | all | S |
| 09 | [Text mode](09-text-mode.md) | none (DLL side implemented) | S |
| 10 | [Conversation mode](10-conversation-mode.md) | removed, see [40](40-dialog-system.md) | M |
| 11 | [Campaign: sequence of game events](11-campaign.md) | 09, 10 (DLL side implemented) | M |
| 12 | [Battle state history (rewind)](12-battle-state-history.md) | none (DLL side implemented) | M |
| 13 | [Line of fire: sight-blocking tiles](13-line-of-fire.md) | 12 (implemented) | M |
| 14 | [Withdraw: a unit leaves the battle alive](14-withdraw.md) | 12 (implemented) | S |
| 15 | [Corner fire: lean out of cover to shoot](15-corner-fire.md) | 13 (implemented) | S |

### Grid.dll roadmap (planned)

Start at [16 Grid roadmap](16-grid-roadmap.md): it maps 30 grid-system requirements to what `Grid.dll` does today and
gives the order, decisions and phase rules. Tests for these tasks go to `GridTests`, headers to `Grid/Public`.

| # | Feature | Depends on | Size |
|---|---------|------------|------|
| 16 | [Grid roadmap](16-grid-roadmap.md) | — | — |
| 17 | [Grid test coverage for supported features](17-grid-test-coverage.md) | none | M |
| 18 | [Grid bug fixes](18-grid-bugfixes.md) | none | S |
| 19 | [Index ↔ coordinate helpers](19-grid-index-helpers.md) | none | S |
| 20 | [Reachability regions](20-grid-regions.md) | 18 | S |
| 21 | [Area-of-effect shapes](21-grid-area-shapes.md) | 18 | M |
| 22 | [Grid change notices](22-grid-change-notices.md) | none | S |
| 23 | [Thread-safe queries](23-grid-thread-safety.md) | none | M |
| 24 | [Grid objects and footprints](24-grid-objects.md) | 18 | L |
| 25 | [Interaction points](25-grid-interaction-points.md) | 24 | M |
| 26 | [Free placement helper](26-grid-free-placement.md) | 24 | S |
| 27 | [Multiple agent navigation](27-grid-multi-agent.md) | 24 | M |
| 28 | [Edge walls, doors and windows](28-grid-edge-walls.md) | 18 | L |
| 29 | [Cover detection](29-grid-cover.md) | 28 | M |
| 30 | [Tile elevation](30-grid-elevation.md) | none | M |
| 31 | [Multiple floors and stairs](31-grid-floors.md) | 30 | L |
| 32 | [Grid resizing](32-grid-resizing.md) | 18, 24 | M |
| 33 | [Grid save and load](33-grid-serialization.md) | 24, 28, 30 | M |
| 34 | [Benchmark and stress tests](34-grid-benchmark.md) | 24 | M |
| 37 | [Battlefield spatial and terrain roadmap](37-battlefield-spatial-roadmap.md) ([API](37-battlefield-spatial-api.md), [questions](37-questions.md)) | 16 | L |

### Dialog

| # | Feature | Depends on | Size |
|---|---------|------------|------|
| 40 | [Dialog system](40-dialog-system.md): a new `Dialog.dll`, phases P1 to P9 ([questions and decisions](40-dialog-questions.md)) | 10 | L |

### Gameplay rework (asked for by the game)

| # | Feature | Depends on | Size |
|---|---------|------------|------|
| 35 | [Occlusion: units in the line of fire, and the stray hit](35-occlusion-and-stray-hit.md) | 06, 13 (implemented) | S |
| 36 | [Reaction attack: a shot outside the unit's turn](36-reaction-attack.md) | 06, 13, 15 (implemented) | S |
| 38 | [Economy system: generic resources and a ledger](38-economy-system.md) (implemented, [Economy.dll](../economy.md)) | none | L |

### Movement.dll

| # | Feature | Depends on | Size |
|---|---------|------------|------|
| 39 | [Movement system: free walking, interaction, pushing](39-movement-system.md) (implemented; [questions](39-movement-questions.md)) | 18 | L |

01 to 04 are independent and can be done in any order. The game project can start its non-DLL work (Lua host, terminal, renderer) in parallel; it needs 08 before it can use the new APIs.

Size: S = under half a day, M = about a day, L = several days (split into the phases of the task page).

## Out of scope for the DLL (stays in Lua on the game side)
Weapon triangle, hit/crit/avoid formulas, counterattacks, follow-up attacks, XP and levels, growths, classes, terrain names and bonuses, enemy AI, objectives, unit and map data.
