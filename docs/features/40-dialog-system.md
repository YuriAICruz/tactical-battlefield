# 40 Dialog system (`Dialog.dll`)

Status: **implemented** (P1 to P8; P9 in part, see [40-dialog-questions.md](40-dialog-questions.md)). Usage:
[dialog.md](../dialog.md).

Numbers below are the 120 expected test ids, as they were given.

## Where things stand

| Today | Where |
|---|---|
| A line graph with choices, jumps and recorded attributes | `FConversation` in `Battlefield/Public/Core/Conversation.h`, [10](10-conversation-mode.md) |
| Lua binding (`bf.conversation`, `bf.show_conversation`) | `BattlefieldGame`: `Core/Private/LuaSequences.cpp` |
| Screen and keys | `BattlefieldGame`: `FGame::ShowConversation`, `FGame::UpdateConversation` in `Core/Private/GameScreens.cpp` |
| Speakers, texts, scenes | `BattlefieldGame`: `scripts/data/talks.lua`, checked by `main.validate_talks()` |
| Choices that give gifts | `BattlefieldGame`: `scripts/rules/campaign_driver.lua` |

Missing: conditions, variables, placeholders, portraits, text reveal, actions, several sessions, mid-talk save state,
localisation.

## Goal and boundaries

A new library **`Dialog.dll`** (folder `Dialog/`), pure C++20, built like `Grid.dll`. It depends on **nothing** else in
this repo. It holds no game rules, text, keys or drawing: ids and values come from the client.

```plantuml
@startuml
title Layers
skinparam componentStyle rectangle
package "BattlefieldGame" {
  component "Lua: scenes, speakers, texts,\ngame rules" as L
  component "Core: bf.dialog.*, adapters,\nsaves, view block" as C
  component "Terminal front end" as T
}
component "Dialog.dll (new)" as D
component "Movement.dll (planned, 39)" as M
T --> C : GameApi.h
C --> L : queries, actions
C --> D : commands, Advance(dt)
D ..> C : ports and events
C --> M : lock / unlock
@enduml
```

### How it talks to other systems

| System | Direction | Interface |
|---|---|---|
| Input | in | abstract commands: `Press`/`Release` of Confirm, Cancel, Up, Down |
| UI | out | `FDialogView` snapshot (speaker, portrait, visible text, choices, indicators, layout) |
| Game state (inventory, quest, relationship, time) | pulled | `IDialogState::Query(source, key)` |
| Actions (quest, inventory, animation) | pushed | `IDialogActions::Execute(action)`, optional wait until `Complete(token)` |
| Text and language | pulled | `IDialogText::Resolve(textId, language)` |
| Movement and pausable systems | pushed | `IDialogLocks::Acquire(reason)` returns a token; release by token |
| Everyone else | pushed | listener events (started, line shown, line finished, choice, finished, cancelled, error) |

## Types

```plantuml
@startuml
title Dialog.dll types
class FDialogManager {
  +Register(definition) : report
  +Start(dialogId, context) : sessionId
  +Press / Release(sessionId, command)
  +Advance(dt)
  +Suspend / Resume / Cancel / Skip(sessionId)
  +GetView(sessionId) : FDialogView
  +Save() / Load(snapshot)
  +Subscribe(listener)
}
class FDialogDefinition
class FDialogNode {
  speaker, textId, expression
  choices, branches, actions
  auto delay, params
}
class FDialogSession {
  current node, reveal progress
  local variables, choice history
  done actions, lock tokens
}
class FSpeakerDefinition
class FCondition {
  source, key, operator, value
}
class FVariableStore
class FDialogValidator
FDialogManager *-- FDialogDefinition
FDialogManager *-- FDialogSession
FDialogManager *-- FSpeakerDefinition
FDialogManager *-- FVariableStore : global
FDialogDefinition *-- FDialogNode
FDialogNode *-- FCondition
FDialogSession *-- FVariableStore : local
FDialogManager ..> FDialogValidator
@enduml
```

## One line, from show to next

```plantuml
@startuml
title Node execution
start
:enter node;
:run its actions in order (skip ones already done);
:pick branch by conditions, else fallback;
if (node has text?) then (yes)
  :resolve text, replace placeholders;
  :reveal over time (Confirm shows all);
  :emit LineShown, then LineFinished;
  if (choices?) then (yes)
    :wait for an enabled choice;
  else (no)
    :wait for Confirm or the auto delay;
  endif
endif
if (next node?) then (yes)
  :enter it;
else (no)
  :release locks, emit Finished;
endif
stop
@enduml
```

## Design decisions

| # | Decision | Recommended | Why |
|---|---|---|---|
| D1 | Old `FConversation` | keep it until the game has moved, then remove in its own task | the game keeps working; removal is a breaking change. **Removed 2026-12-23** |
| D2 | Data files (119) | Lua files, read by the game, passed to the DLL as definitions | same as talks today; the DLL needs no parser. 119 is then tested in the game |
| D3 | Text | the DLL stores ids, asks `IDialogText`, then fills `{placeholders}` | languages stay client data (responsibility 15) |
| D4 | Long text (30) | the DLL wraps and pages with a columns and rows limit the UI gives; width = UTF-8 code points | testable without a screen |
| D5 | Loops (112) | a loop the player can leave is allowed; a loop with no exit, or with no input, is an error | "ask me again" lines are normal |
| D6 | Unreachable nodes (113) | warning, not error | drafts stay playable |
| D7 | Repeat of actions (116) | once per session by default; an action may ask for every visit | no double rewards in loops or after load |
| D8 | Conditions | list of (source, key, operator, value), all must pass; a client callback for special cases | covers 53-58, 107 without rules in C++ |
| D9 | Time | passed in by `Advance(dt)` | same result at any frame rate, easy tests |
| D10 | Calls made inside a callback | queued and run after it returns | same as `FConversation` |

## Phases

One branch per phase, reviewed before the next. New tests go in `DialogTests` (suite `Hellmarch.Dialog.*`).

| # | Phase | Tests | Count | Size |
|---|---|---|---|---|
| P1 | Library skeleton, definitions, validation, sessions, linear and branching flow | 1-10, 51, 52, 60, 111-113, 115 | 17 | M |
| P2 | Speakers, portraits, text reveal, wrapping, missing text | 11-30, 114 | 21 | L |
| P3 | Input commands and choices | 31-50 | 20 | M |
| P4 | Conditions, variables, placeholders | 53-59, 61-70, 107 | 18 | M |
| P5 | Events, actions, waiting for animations | 71-80, 109, 116 | 12 | M |
| P6 | View model: window, layout, alignment, indicators | 81-90 | 10 | S |
| P7 | Sessions rules, locks, interaction, auto, skip, interrupt, resume | 91-106, 108, 110 | 18 | L |
| P8 | Save, restore, data loading, isolation | 117-120 | 4 | S |
| P9 | Game integration (tasks in `BattlefieldGame`) | game tests | - | L |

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
P1 --> P4
P2 --> P3
P4 --> P5
P3 --> P6
P3 --> P7
P5 --> P7
P6 --> P9
P7 --> P8
P8 --> P9
@enduml
```

## Notes on the harder tests

| Test | Rule |
|---|---|
| 9 | empty or blank lines are rejected, unless the node is marked as action-only |
| 20 | per speaker policy: keep the name and hide the portrait (default), cancel, or jump to a node |
| 36 | only dialog commands reach the DLL; the game never forwards movement input to it |
| 37, 38 | one press gives one step; holding repeats only when a repeat delay is set |
| 50 | all choices disabled: take the fallback node, else end with an error event |
| 92, 120 | each session owns its variables, history and tokens; only global variables are shared |
| 94, 95 | the DLL releases only its own token, so another system's lock stays |
| 118 | restore gives the same node, reveal progress and done actions; definitions are not saved |

DLL tests use fakes for every port. The real keys, screen and movement lock are checked again in P9.

## Game integration (P9)

| Work | Note |
|---|---|
| `bf.dialog.*` bindings and port adapters | beside `LuaSequences.cpp` |
| `bf.conversation` scenes run on the new DLL | `talks.lua` format stays valid; new fields are optional |
| View block and renderer: portraits, reveal, indicators | changes `GameApi.h`, so front ends are rebuilt together |
| Dialog state in the save file | new save version and migration |
| Startup check of dialog data | extends `main.validate_talks()` with the DLL report |
| Manuals | both books |

`BattlefieldEngine` story screens are a later, separate task there.

The first integration did only part of this table: see "P9" in [40-dialog-questions.md](40-dialog-questions.md).

## Risks

* **Size.** A new DLL, about 120 tests and the game move are several weeks. P1 to P3 already give a usable dialog.
* **Key release.** A POSIX terminal does not report it, so hold-to-repeat (38) works only in the DLL and on Windows.
* **Two dialog systems** exist until D1 is finished.
* **Existing game tests** (`Conversation.*` in `Tests/CoreTests.cpp`) must pass unchanged. Any change to them needs a
  yes first.
* [39](39-movement-system.md) names `FConversation` in its diagram; update it when P9 lands.

## Files (per phase)

`Dialog/` (CMake, `Public`, `Private`), `DialogTests/`, root `CMakeLists.txt`, `docs/architecture.md`,
`docs/building.md`, `docs/testing.md`, `docs/extension-points.md`, `README.md`.

## Questions to confirm

1. Replace `FConversation` in the end (D1)?
2. Lua for dialog files (D2), or must the DLL read a file format itself?
3. Is the loop rule (D5) right?
4. Stop for a first game release after P3 plus a small P9, or build all phases first?
