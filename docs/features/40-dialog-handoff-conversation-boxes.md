# 40 Dialog system: handoff to the conversation boxes task

For the session "Conversation boxes planning" (`fdd4657f-4e86-4a5e-856a-1c1703d22650`), which plans dialog boxes with
portraits. The owner moved the unfinished visual work of dialog phase 9 to a later task (2026-12-22).

## Where the work is

Neither branch is merged into `master` / `develop`, and nothing is pushed.

| Repository | Folder | Branch |
|---|---|---|
| `BattlefieldCpp` | `E:\Projects\cpp\BattlefieldCpp-dialog` | `feature/dialog` |
| `BattlefieldGame` | `E:\Projects\cpp\BattlefieldGame-dialog` | `feature/dialog` (from `develop`) |

Start the boxes work from the game's `feature/dialog`, or merge it first. The game needs the DLL package 1.5 with
`Dialog` installed (`Generate.bat install`).

## What this changes in the boxes plan

```plantuml
@startuml
title Today
[scripts: talks.lua] --> [bf.conversation]
[bf.conversation] --> [FDialogConversation\n(game adapter)]
[FDialogConversation\n(game adapter)] --> [Dialog.dll] : graph only,\nno texts or speakers
[bf.conversation] --> [DrawConversation] : unchanged screen
@enduml
```

- **"The DLL does not change" still fits**, but the game now runs conversations through `Dialog.dll`
  (`Core/Private/DialogConversation.cpp`).
- **Step 6 (text pages):** `Dialog.dll` already wraps, pages and reveals text (`FitText`, `SetPageSize`,
  `SetTextSpeed`, `Next` / `Confirm`, `FDialogView::lines`, `page`, `pageCount`). Use it instead of writing paging in
  the game core.
- **Step 4 (portraits):** `Dialog.dll` already has `FDialogSpeaker` (name, portrait per expression, screen slot), a node
  `expression`, and `FDialogView` (`speakerName`, `portraitVisible`, `portraitId`, `expression`, `slot`,
  `moreIndicator`, `choiceIndicator`).

To use them, the adapter must change, because today it sends the DLL a placeholder text `-` and no speakers:

1. Register the speakers (`RegisterSpeaker`) with their portrait ids.
2. Give the DLL the real texts through an `IDialogText` port, and set the page size from the box width.
3. Draw from `GetView` and advance with `Confirm`, so pages work. `Advance` uses `Next` today.
4. Call `Tick` each frame if text should appear gradually.

Full API: `E:\Projects\cpp\BattlefieldCpp-dialog\docs\dialog.md`.

## Also left for later

- `bf.dialog.*` script bindings (conditions, variables, actions, speakers): no game data uses them yet.
- Dialog state in the save file (`Save` / `Restore` exist in the DLL): the game cannot save during a conversation today.

## Behaviour to keep

- `bf.conversation` keeps its API; `scripts/tests/sequences_test.lua` and `dialog_conversation_test.lua` cover it.
- A conversation with no way to its end does not start, and the startup check names the scene.

## Portraits

The boxes session drew 12 original portraits, one per speaker id, in a temporary folder:
`C:\Users\Pichau\AppData\Local\Temp\claude\s\456062671223\scratchpad\portraits` (script `..\portraits.py`). Copy them
into the repository early: that folder can be cleared.
