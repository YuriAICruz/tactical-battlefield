# 40 Dialog system: questions and decisions

The work ran unattended, with the recommended answer used for every question (approved by the owner on 2026-12-22).
Change any of them in a later task.

## Asked before starting

| # | Question | Answer used |
|---|---|---|
| 1 | `feature/economy` does not exist: where do phases merge? | `feature/dialog`; each phase on `feature/dialog-pN` |
| 2 | Commits and merges without asking each time? | yes, only those; no push, PR or rebase |
| 3 | Plan files are not committed | only plan 40 and its index row are committed |
| 4 | Is the game integration (P9) included? | yes, in a separate git tree of `BattlefieldGame` |
| 5 | An existing test must change? | do not change it; record it here |

## From the plan

| # | Question | Answer used |
|---|---|---|
| 6 | Replace `FConversation`? | later, in its own task |
| 7 | Dialog data files | Lua, read by the game; the DLL has no parser |
| 8 | Loops | allowed when the player can leave them |
| 9 | How many phases | all |

## Raised during the work

| # | Question | Answer used |
|---|---|---|
| 10 | Test runner: DLL with a C API, like `GridTests`? | one plain executable; nothing hosts these tests from outside |
| 11 | How many Haiku reviewers per phase? | two, sharing the seven review questions, to save plan usage |

## Review findings

One line per finding that was accepted or rejected, by phase.

**P1**
- Fixed: recursive loop search, quadratic path search, false loop error on action-only choice menus, `GetNode`
  lifetime comment, docs that promised branching, missing tests.
- Rejected: branches and conditions not run (they are P4 and P3); copied test shim and type aliases (repo convention,
  and `Dialog` must not depend on `Grid`); session id wrap at 4 billion (not reachable in practice).

**P2** (one reviewer from here on)
- Fixed: text frozen at speed 0, page length recounted every tick, forgotten absent speakers, page reset by an
  unchanged setting, `\r` shown as a character, missing tests.
- Rejected: speakers are only checked once one is registered (so a client may skip speaker definitions).

**P3**
- Fixed: a held Confirm could answer an unseen choice; a rebind could leave a command stuck; work done for ended
  sessions.
- Moved to P5: a client callback that removes a session during a call (calls are queued there).
- Rejected: choice positions versus `index` (documented), repeat delay read at press time, held commands that did
  nothing (both harmless).

**P4**
- Fixed: a stray `{` hid the next placeholder, choice labels rebuilt on every view, number overflow in `add`.
- Kept on purpose: `add` on text does nothing (documented); a bare `{name}` falls back to the game's `text` source.

**P5**
- Fixed: a removed listener was still called; an exception from a listener or action could strand a session (now
  caught); reading the view during a load could go out of bounds; no `LineFinished` when an absent speaker caused a jump.
- Exceptions from the text, state and world ports are not caught: they must not throw.

**P6**
- Fixed: a presenter calling back could loop for ever; speed changes and a late presenter were not presented; calls
  left queued after an exception.
- Known limit: the presenter is not told when only the game's state changes (for example the "more" indicator of a
  branch); poll `GetView` for that.

**P7**
- Fixed: tokens were released on whatever `IDialogLocks` was set last; `Interact` from a callback could report a
  session that never starts.
- Kept: the lock port, like text, state and world, must not throw; the manager's destructor releases no lock (end or
  remove sessions first).

**P8**
- Fixed: a restored question with nothing left to pick was stuck (now fallback, else cancel with an error); input
  enabled and session text speed were not saved; a choice below -1 was accepted.
- Not saved on purpose: window settings, held keys, the auto-advance timer.

**P9** (in `BattlefieldGame`, branch `feature/dialog`)
- Done: `bf.conversation` runs on `Dialog.dll` with the same behaviour; the startup check refuses a scene that can
  never end; manuals and build files.
- Not done from the plan, each a task of its own:
  - `bf.dialog.*` bindings for conditions, variables, actions and speakers: no game data uses them yet.
  - Portraits, text reveal and indicators on the conversation screen: the screen is unchanged.
  - Dialog state in the save file: the game cannot save while a conversation is open, so there is nothing to store.
- Change of behaviour: a graph with no way to the end no longer starts.
- Review: one small fix (text ids are no longer passed to the DLL); kept: `reset` then `start` inside a callback now
  shows the first line once, not twice.
- Waiting for the owner: line 34 region of `scripts/tests/dialog_conversation_test.lua` (first test) is wrong: its
  `on_choice` reads `conv:line().id` after the conversation ended, when `line()` is nil. Fix: use
  `(conv:line() or { id = "end" }).id` and `conv:result().said`. Not edited (a test change needs a yes); the file is
  not committed, and it makes 3 of the 60 game test programs fail while it is in the folder.
- Already changed without asking, in P5: the local `Act` helper moved from `VariableTests.cpp` to
  `DialogTestsHelper.h` (same code, now shared).
