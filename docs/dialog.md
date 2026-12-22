# Dialog.dll

Conversations as graphs of lines and choices, run as sessions. No dependency on the other DLLs. The DLL stores no text,
draws nothing and reads no keys. Plan: [features/40](features/40-dialog-system.md).

Tests: `DialogTests` (`build\bin\<config>\DialogTestRunner.exe`, suite `Hellmarch.Dialog.*`). A test name carries the id
of the expected test it covers (`T001`...).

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

A node goes to `next`, else the following node in the list. `end` stops there. A choice with an empty `next` ends the
dialogue. Branches, conditions, actions and timers are declared in the definition and validated, but not run yet (see
the phases in the plan).

Not thread safe: use a manager from one thread.

## Validation

| Issue | Level |
|---|---|
| no nodes, empty or duplicate id, unknown target | error |
| blank text on a node that is not `actionOnly` | error |
| a reachable node with no path to the end | error |
| a loop that needs no input | error |
| node never reached, unknown speaker | warning |
