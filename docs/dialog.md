# Dialog.dll

Conversations as graphs of lines and choices, run as sessions. No dependency on the other DLLs. The DLL stores no text,
draws nothing and reads no keys. Plan: [features/40](features/40-dialog-system.md).

Tests: `DialogTests.dll`, run by `build\bin\<config>\DialogTestRunner.exe` (suite `Hellmarch.Dialog.*`, C API in
[testing.md](testing.md)). A test name carries the id of the expected test it covers (`T001`...).

## Build and install

Built with the rest of the repo. `cmake --install` puts `Dialog.dll` and the `Dialog` package in the prefix:
`find_package(Dialog CONFIG)` then `Dialog::Dialog`.

## Definitions and sessions

| Call | Meaning |
|---|---|
| `Register(definition)` | validates and stores; on errors nothing changes |
| `Create(id)` / `Start(session)` | a new run of a dialogue |
| `Next(session)` | advances a line without choices |
| `Choose(session, i)` | picks a choice |
| `GetState` / `GetNode` / `Remove` | read and drop a session |

A node goes to the first branch whose conditions pass, else `next`, else the following node in the list. `end` stops
there. A branch or choice with an empty target ends the dialogue. An `actionOnly` node without choices is passed at
once. Timers are declared but not run yet (see the phases in the plan).

Not thread safe: use a manager from one thread.

## Speakers and text

The client plugs in `IDialogText` (text id and language to text) and `IDialogWorld` (who is still there), registers
`FDialogSpeaker` entries, and draws the `FDialogView` returned by `GetView`.

| Call | Meaning |
|---|---|
| `SetTextSpeed`, `SetSessionTextSpeed` | characters (UTF-8 code points) per second, 0 = at once |
| `Tick(seconds)` | reveals text |
| `Confirm` | shows the rest of the page, else like `Next` |
| `SetPageSize(columns, rows)` | wraps and pages long lines; lines on screen return to page 1 |
| `NotifyUnavailable(speaker)` | per speaker: hide the portrait (default), jump to a node, or cancel |

A missing text shows as `[textId]` with `FDialogView::missingText` set. `Choose` works once the last page is shown.

## Input and choices

The client maps keys and buttons to its own action names, and `Bind`s them to `Confirm`, `Cancel`, `Up`, `Down`.
Unbound actions (movement, for example) do nothing. A command is handled once until released; `SetRepeat` makes a held
one repeat from `Tick`, at most once per tick. `SetInputEnabled(session, false)` ignores input and forgets held keys.

`Cancel` follows the dialogue's `cancelPolicy`: ignore (default), skip (only when `skippable`) or cancel.

A choice is disabled when a condition fails; it is shown so, or left out with `hideWhenDisabled`. Conditions compare a
variable (`local`, `global`) or a value of `IDialogState`. The cursor starts on `defaultChoice` if enabled. With no
enabled choice the node's `fallback` is taken, else the session is cancelled.

## Values

| Source | Meaning | Never set |
|---|---|---|
| `local` | variables of one session | 0 or "" |
| `global` | variables of the manager | 0 or "" |
| `choice` | key `dialogId/nodeId`, value = the id last chosen there | "" |
| anything else | `IDialogState::Query` | the condition fails |

Actions `set_local`, `add_local`, `set_global`, `add_global` change variables: on entering a node, and on a choice.
`add` saturates at the int64 limits and does nothing when either side is text.
Text, choice labels and speaker names may hold `{name}` (local, then global, then `Query("text", name)`) or
`{source:key}`. `{{` is a literal brace; what cannot be resolved stays as written.

## Events and actions

`Subscribe` receives `Started`, `LineShown`, `LineFinished` (the player leaves a line), `ChoiceMade`, `Finished`,
`Cancelled` and `Error`. Calls made from a listener or a port are queued and run after the current call. An exception
from a listener is swallowed; one from an action raises `Error`, and cancels the session if it had to wait for it.

Actions other than the variable ones go to `IDialogActions::Execute`, in order. Each runs once per session unless
`everyVisit` is set. With `wait`, the session is `Waiting` (no window, no input) until `Complete(token)`.

## UI

A UI polls `GetView`, or implements `IDialogPresenter`: `Present(session, view)` after any call that changes what is
shown, `Hide(session)` when the window closes. The view carries the definition's `FDialogWindow` (layout id, anchor,
offset, alignment, size), `moreIndicator` and `choiceIndicator`. `SetWindow` changes it for one session (a new size
wraps again); `SetPortraitVisible` hides the portrait only.

## Lifecycle

| Feature | How |
| --- | --- |
| One session per actor | `SetExclusive(true)` with `Create(dialog, actor)` |
| Movement lock, paused systems | `IDialogLocks`; taken on start, released when the session ends, is removed or suspended |
| NPCs and objects | `BindInteraction(target, dialog)`, then `Interact(target, actor)`; 0 if the target is unavailable |
| Auto advance | `autoSeconds` on a node; a `scripted` dialogue advances every line, picks `defaultChoice`, ignores input |
| Skip | `Skip`: to the next choice, waiting action or the end, running actions; not if `skippable` is false |
| Interrupt and resume | `Suspend` / `Resume`, or `Cancel` |

## Save games

`Save(session, snapshot)` and `SaveShared()` give plain data for the game to write; `Restore` and `RestoreShared` build
it again after the dialogues are registered. Restoring raises no events and repeats no action; an action that was being
waited for counts as done; choice conditions are checked again; a removed dialogue or node gives 0. Window, text speed
and input settings are not saved. Sessions share only globals and remembered choices.

## Validation

| Issue | Level |
|---|---|
| no nodes, empty or duplicate id, unknown target | error |
| blank text on a node that is not `actionOnly` | error |
| a reachable node with no path to the end | error |
| a loop that needs no input | error |
| node never reached, unknown speaker | warning |
