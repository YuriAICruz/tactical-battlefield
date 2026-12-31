# 39 Movement system (free walking, interaction, pushing)

Status: **implemented** (1.5.0; behaviour revised in 1.6.0, see the second round in the questions file; the package accepts only the same minor version, so a 1.5 user does not get 1.6). First user: camp mode (`BattlefieldGame/docs/hellmarch-zero/camp.md`). The API is in
`Movement/Public/Core` (`MovementSystem.h`, `MovementTypes.h`), the tests in `MovementTests`, and the choices made while
building in [39-movement-questions.md](39-movement-questions.md). The plan below is kept as written.

## Decided

| Topic | Decision |
|---|---|
| Home of the code | a separate `Movement.dll` |
| Camp movement | free walking, cell by cell, like an old JRPG: no turns, no movement limit, hold a direction to keep walking |
| Pushing | the DLL must support it (P6, P7, tests 81-100); the game uses it in a later feature |
| POSIX terminal | one step per key press; the system's key repeat keeps walking |
| Pushing, since 1.6.0 | with `Interact`, not by walking into the object; a row weighs the sum of its objects |

## Responsibilities

1. Receive movement commands from the Input System.
2. Translate directional input into grid movement.
3. Check that the destination cell is walkable.
4. Move actors between grid cells.
5. Manage movement animation and timing.
6. Stop actors from sharing a cell when prohibited.
7. Handle interactions with objects, NPCs, doors, signs and other map elements.
8. Support directional interaction with adjacent cells.
9. Push movable objects, including Sokoban puzzles.
10. Restrict movement during dialogs, cutscenes and other states.
11. Support many controllable and non-controllable actors.
12. Expose movement and interaction events to other systems.

**Boundaries.** `FGrid` stays the only owner of coordinates, occupancy, walkability and grid queries. The dialog system
keeps running dialogs. Camp rules (candle, one action per person) are Lua.

## Where it lives

A separate `Movement.dll` in `BattlefieldCpp` (**decided**), pure C++20. It links `Grid.dll` only, never
`Battlefield.dll`, and `Battlefield.dll` does not link it.

| Part of the DLL (set up in P1) | Plan, following `Grid/CMakeLists.txt` |
|---|---|
| Folder | `Movement/` at the root, with `Public/`, `Private/`, `CMakeLists.txt` |
| Export macro | `MOVEMENT_API`, built with `MOVEMENT_EXPORTS` |
| Package | `find_package(Movement CONFIG)` gives `Movement::Movement` and finds `Grid`; headers in `include/Movement`; `d` suffix in Debug |
| Tests | `MovementTests` DLL and its console runner, like `GridTests` |
| Game | `BattlefieldGame` links it and copies it next to the exe (P9) |

```plantuml
@startuml
title Movement system layers
skinparam componentStyle rectangle
package "BattlefieldGame" {
  component "Lua: camp rules, actors,\nobjects, interactions" as L
  component "Core: Camp state, bf.walk.*,\nkeys to commands" as C
  component "Terminal front end" as T
}
package "BattlefieldCpp" {
  component "Movement.dll (new)" as M
  component "Grid.dll" as G
  component "Dialog.dll" as B
}
T --> C : GameApi.h
C --> L : hooks
C --> M : commands, Advance(dt), events
C --> B : dialogs
M --> G : queries, MoveUnitToTile
@enduml
```

```plantuml
@startuml
title Movement.dll types
class FMovementSystem {
  +AddActor(def, cell) / RemoveActor(id)
  +Press(id, dir) / Release(id, dir)
  +RequestMove(id, dir, source)
  +Face(id, dir)
  +Teleport(id, cell)
  +Lock(id, reason) / Unlock(id, reason)
  +Interact(id) / FinishInteraction(id, result)
  +Advance(dt) / SetPaused(bool)
  +Save() / Load(snapshot)
  +Subscribe(listener) / Unsubscribe(handle)
}
class FMover {
  entity : FGridEntity
  facing
  walk and run duration
  lock reasons
  control : Player, Script, None
}
class FMapObject {
  push rules
  interaction data (opaque ids)
  cell or interaction position
}
class FInputState
class FInteractionResolver
class FPushResolver
class FGrid
FMovementSystem *-- FMover
FMovementSystem *-- FMapObject
FMovementSystem *-- FInputState
FMovementSystem --> FInteractionResolver
FMovementSystem --> FPushResolver
FMovementSystem --> FGrid : reference, not owned
@enduml
```

## One step

```plantuml
@startuml
title One movement request
start
:command (input or script);
if (locked, paused, or already moving?) then (yes)
  :reject with a reason;
  stop
endif
:turn to face the direction;
if (pushable object ahead?) then (yes)
  :check the whole chain first;
else (no)
  :ask the grid: inside and not blocked?;
endif
if (allowed?) then (no)
  :emit MoveBlocked or PushFailed;
  stop
endif
:commit in the grid now (farthest object first);
:emit MoveStarted;
while (elapsed < duration?) is (yes)
  :Advance(dt);
endwhile (no)
:emit MoveFinished;
stop
@enduml
```

## Design decisions

| # | Decision | Recommended | Why |
|---|---|---|---|
| M1 | Home of the code | separate `Movement.dll` (**decided**) | keeps combat out, testable alone |
| M2 | When the grid changes | at the **start** of a step | two actors can never claim one cell; no reservation table. Only the visual position lags |
| M3 | Blocking things | each is one `FGridEntity` on its tile | the grid stays the only occupancy truth. A wide object (lorry) uses several |
| M4 | Passable things (rug, mark, sign on a wall) | registry entry with an interaction position, no tile claim | covers tests 16, 66, 67 without [24](24-grid-objects.md) |
| M5 | Timing | time passed in by `Advance(dt)`; leftover time carries to the next step | same result at any frame rate |
| M6 | Events | listener list; calls made inside a callback are queued | same pattern as `FConversation` |
| M7 | Input | `Press` / `Release` with a policy (default: newest wins) and a mode (`Tap`, `Hold`) | holding keys needs release events |
| M8 | Diagonals | facing may be 8-way; stepping stays 4-way | the grid has 4 neighbours |

## Grid changes needed

* **Forget a unit.** `FGrid::RemoveUnitFromTile` clears the tile but keeps the unit's position record. A destroyed actor
  leaves a stale pointer, and moving a removed unit again can hit an `assert` in `MoveUnitToTile`. Add `ForgetUnit`
  (needed for tests 113 and 114), in its own commit with a `GridTests` test.
* **Check before moving.** `MoveUnitToTile` logs an error on a blocked tile, so Movement asks `IsValid` and `IsBlocked`
  first. A blocked step is normal play.
* Not needed: [22](22-grid-change-notices.md), [24](24-grid-objects.md), [27](27-grid-multi-agent.md).

## Phases

One branch per phase, reviewed before the next. New tests go in `MovementTests`. Numbers are the 120 test ids.

| # | Phase | Tests | Count | Size |
|---|---|---|---|---|
| P1 | Skeleton, steps, grid use, facing, move events | 1-18, 41-50, 101-104, 109, 110 | 34 | L |
| P2 | Timing, concurrency, teleport, destruction | 19, 20, 31-40, 111-113, 115-117 | 18 | M |
| P3 | Input: hold, repeat, delays, priority | 21-30 | 10 | M |
| P4 | Locks, scripted movement, actor kinds | 51-60 | 10 | S |
| P5 | Interaction and interaction events | 61-75, 77-80, 105, 106 | 21 | L |
| P6 | Single and chain-safe pushing | 81-90, 99, 100, 107, 108, 114 | 15 | M |
| P7 | Advanced pushing | 91-98 | 8 | M |
| P8 | Save, load, many actors | 118-120 | 3 | S |
| P9 | Game integration: dialog, keys, camp | 76 (plus game tests) | 1 | L |

```plantuml
@startuml
title Phase order
rectangle P1
rectangle P2
rectangle P3
rectangle P4
rectangle P5
rectangle P6
rectangle P7
rectangle P8
rectangle P9
P1 --> P2
P2 --> P3
P2 --> P4
P4 --> P5
P2 --> P6
P6 --> P7
P5 --> P8
P5 --> P9
P3 --> P9
@enduml
```

**Camp needs P1 to P5, then P9.** P6 and P7 are part of the DLL, but the first camp does not wait for them. P1
already treats a step as "move one or more entities together or none", so pushing adds no rework. Using pushing in the
game (Lua data, screens, saves) is a later `BattlefieldGame` feature.

## Test groups

| Phase | Test file | Notes on the harder ones |
|---|---|---|
| P1 | `WalkTests`, `FacingTests`, `EventTests` | 7 compares the visual and grid cells after `Advance`; 9: two held keys give one straight step |
| P2 | `TimingTests`, `LifecycleTests` | 39: one 1.0 s call and 60 small calls end equal; 20: queued step, then the cell is filled |
| P3 | `InputTests` | driven by `Press`, `Release` and fake time |
| P4 | `LockTests` | locks are counted by reason, so ending a cutscene does not free a dialog lock |
| P5 | `InteractionTests` | priority: facing cell, then current cell; then a priority number, then lowest id |
| P6, P7 | `PushTests`, `ChainPushTests` | 99, 100: compare the whole occupancy before and after a failed push |
| P8 | `PersistenceTests` | save mid-step restores the committed cell and the time left |
| P9 | `BattlefieldGame` core and Lua tests | real keys, a real conversation |

Pushing extras (93, 95, 96, 98) are data on the object (required helpers, allowed directions, allowed tile tags,
required strength) checked by one rule function, plus a client callback for special cases. The DLL never knows what a
crate is.

## Game integration (P9, separate tasks in BattlefieldGame)

| Need from camp.md | Work |
|---|---|
| Map with no enemies, no `rout` win | new game state `Camp`, not a battle |
| Campaign node `camp` | add the kind to the campaign driver |
| Camp script per map | camp data file names the map, actors and interactions |
| Hide battle UI | follows from the new state |
| Candle, one action per person, letter | Lua rules; choices stored as campaign attributes |
| Resume in the same camp | save positions, facing, used actions |
| Saved choice leads to a side quest | conditional node in the driver (can wait) |

Docs: `docs/architecture.md`, `docs/building.md`, `docs/testing.md` here; both manuals in `BattlefieldGame` at P9.

## Risks

* **Holding a key in the terminal.** The front end only forwards key presses today. The Windows console can report
  releases, so it uses `Hold` mode; POSIX uses `Tap` mode (decided). Tests 22-29 pass in the DLL either way.
* **Smooth steps in the terminal.** It draws whole cells, so steps jump there. The view carries from, to and progress for
  a later graphical front end.
* **Wider API.** `GameApi.h` gains a state and a view block, so the front ends must be rebuilt with the core.
* **Size.** A new DLL, its tests and the game mode are several weeks of work. Stopping after P5 and P9 gives a working
  camp.

## Open questions

None for the movement system. The story questions stay in `camp.md`.
