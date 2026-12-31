# 39 Movement system: questions and answers

Questions that came up while planning and building [39](39-movement-system.md). The user approved **"go, all
recommended"** and asked for recommended answers to be used and written here.

## Answered by the user

| # | Question | Answer |
|---|---|---|
| U1 | Home of the code | a separate `Movement.dll` |
| U2 | Camp movement | free walking like an old JRPG |
| U3 | Pushing | the DLL supports it; the game uses it later |
| U4 | POSIX terminal | one step per key press |
| U5 | Merge target | `feature/rpg` (not `feature/economy`); one branch per phase |
| U6 | Base branches | `master` (DLL), `develop` (game), `feature/rpg` in both |
| U7 | Commits and merges | approved in advance on the `feature/rpg` branches; no push, PR or rebase |
| U8 | Tests | tests written in this work may change; older tests are not changed |
| U9 | Camp content | the smallest version of `camp.md` with placeholder text |
| U10 | Dialog system | use the existing conversation system; do not wait for `Dialog.dll` |
| U11 | Haiku review | 3 reviewers per phase |

## Answered with the recommendation, then confirmed or changed by the user

In a second round the user went through Q1–Q37 one by one. Rows marked **changed (1.6.0)** replaced the
recommendation; the rest were kept.

| # | Phase | Question | Answer used |
|---|---|---|---|
| Q1 | 1 | Are calls made inside an event listener queued? | Calls run at once. **Events** are queued and delivered in order, after the state is updated |
| Q2 | 1 | Which way is up? | `Up` is `y - 1`, like the map files |
| Q3 | 1 | What if the client clears or moves an actor on the grid itself? | The step is refused with `Detached`; the destructor skips that actor |
| Q4 | 1 | Huge or infinite times? | **changed (1.6.0):** a time over one hour, or infinite, is rejected, and so is a negative walk or run time: `Advance`, `SetDurations`, `SetSpeedScale`, `SetInputConfig` and `AddActor` return false |
| Q5 | 1 | "Movement" also names Battlefield's movement points. Rename? | No. `Movement.dll` is walking in free mode; battle movement points stay in `Battlefield` |
| Q6 | 1 | Move the shared test shim out of `GridTests`? | Not now; `MovementTests` includes it from there |
| Q7 | 2 | Which event does an interrupted step report? | `MoveFinished`: the actor did arrive. `MoveCancelled` is for teleport and removal |
| Q8 | 2 | When does a speed change apply? | **changed (1.6.0):** at once, also to the step under way, keeping how far it got |
| Q9 | 2 | Optional performance items (per-event allocation, scanning idle actors, private members in headers)? | **changed (1.6.0):** done. Dispatch reuses its list and copies no listener, an idle `Advance` returns at once, and the private members are in `FMovementCore` |
| Q10 | 3 | Key held through a pause? | **changed (1.6.0):** no, the player presses again |
| Q11 | 3 | Repeat timing | Counted from the start of a step, so by default walking has no gap |
| Q12 | 3 | Held against a wall | `MoveBlocked` repeats at most 10 times a second |
| Q13 | 3 | Tap mode, press during a step | **changed (1.6.0):** one is kept (`Queued`) and walks after the step; the last one wins; a lock or pause drops it |
| Q14 | 4 | Which locks stop what? | Disabled and Interaction stop everything, scripts wait. Dialog and Cutscene stop the player and `RequestMove`; scripts still walk |
| Q15 | 4 | Is a key held through a lock? | No: the player presses again |
| Q16 | 4 | A blocked scripted step | Ends the script and reports why |
| Q17 | 5 | Who closes an interaction? | The client, with `FinishInteraction`; it closes by itself only if the handler removed the target |
| Q18 | 5 | Opening a door | `SetObjectBlocking(false)` keeps the object and its interaction |
| Q20 | 6 | How are pushes started? | **changed (1.6.0):** with `Interact`, when there is nothing to interact with; walking into it is `Blocked` |
| Q21 | 6 | When does a pushed object "arrive"? | It is committed on the grid at once; `PushFinished` fires when the slide ends |
| Q22 | 7 | Is chain pushing on by default? | No: one object. `SetMaxPushChain` turns it on |
| Q23 | 7 | Who helps with a heavy object? | Actors standing still beside it and facing it; their strength is added |
| Q24 | 7 | Weight of a chain | **changed (1.6.0):** the sum of all its objects |
| Q25 | 7 | Events on special cells | Push events carry the floor tag in `kind`; no extra registry |
| Q26 | 7 | May a helper push from the side? | Yes: only the pusher's cell is behind the object, so helpers stand beside it |
| Q27 | 7 | Where do helpers count? | Around the first object of a chain only |
| Q28 | 8 | What is saved? | **changed (1.6.0):** state and definitions of things and interactions (snapshot version 2); functions are not saved, and an interaction the snapshot does not have is left as it is |
| Q29 | 8 | Keys and interactions after a load | Dropped |
| Q19 | 5 | Order of targets | Facing cells nearest first, then own cell; on a cell: priority, then lowest id |
| Q30 | 9 | Hold mode in the game? | **changed (game):** hold mode on Windows. A recording keeps the steps taken, not the keys, so a replay needs no releases or timing |
| Q31 | 9 | Where is the camp reached from? | A campaign of its own, `camp_demo`; the main campaign is unchanged |
| Q32 | 9 | Is Hale's position saved? | No: a loaded night starts at the camp's player cell; the actions used are kept |
| Q33 | 9 | Choices of two camp nights | Kept apart: `camp_<node>_<attr>` |
| Q34 | 9 | A camp node entered a second time (a defeat route back) | Not handled: it goes straight to the letter. No campaign does this |
| Q35 | 9 | Camp in a computer-only run | **changed (game):** played without a screen: the first people of the list, the first choice of each talk, then the letter |
| Q36 | 9 | Story text | Placeholders; the real lines of camp.md are still to be written |
| Q37 | 9 | Test key counts tied to the camp layout | Kept: the layout is part of what the tests check |
