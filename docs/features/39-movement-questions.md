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

## Answered with the recommendation (change any of them later)

| # | Phase | Question | Answer used |
|---|---|---|---|
| Q1 | 1 | Are calls made inside an event listener queued? | Calls run at once. **Events** are queued and delivered in order, after the state is updated |
| Q2 | 1 | Which way is up? | `Up` is `y - 1`, like the map files |
| Q3 | 1 | What if the client clears or moves an actor on the grid itself? | The step is refused with `Detached`; the destructor skips that actor |
| Q4 | 1 | Huge or infinite times? | A step or one `Advance` is capped at one hour |
| Q5 | 1 | "Movement" also names Battlefield's movement points. Rename? | No. `Movement.dll` is walking in free mode; battle movement points stay in `Battlefield` |
| Q6 | 1 | Move the shared test shim out of `GridTests`? | Not now; `MovementTests` includes it from there |
| Q7 | 2 | Which event does an interrupted step report? | `MoveFinished`: the actor did arrive. `MoveCancelled` is for teleport and removal |
| Q8 | 2 | When does a speed change apply? | From the next step |
| Q9 | 2 | Optional performance items (per-event allocation, scanning idle actors, private members in headers)? | Not done: negligible for a camp |
| Q10 | 3 | Key held through a pause? | It walks after the pause, unless released first |
| Q11 | 3 | Repeat timing | Counted from the start of a step, so by default walking has no gap |
| Q12 | 3 | Held against a wall | `MoveBlocked` repeats at most 10 times a second |
| Q13 | 3 | Tap mode, press during a step | Dropped, not queued |
| Q14 | 4 | Which locks stop what? | Disabled and Interaction stop everything, scripts wait. Dialog and Cutscene stop the player and `RequestMove`; scripts still walk |
| Q15 | 4 | Is a key held through a lock? | No: the player presses again |
| Q16 | 4 | A blocked scripted step | Ends the script and reports why |
| Q17 | 5 | Who closes an interaction? | The client, with `FinishInteraction`; it closes by itself only if the handler removed the target |
| Q18 | 5 | Opening a door | `SetObjectBlocking(false)` keeps the object and its interaction |
| Q20 | 6 | How are pushes started? | By stepping into a pushable object; no extra button |
| Q21 | 6 | When does a pushed object "arrive"? | It is committed on the grid at once; `PushFinished` fires when the slide ends |
| Q22 | 7 | Is chain pushing on by default? | No: one object. `SetMaxPushChain` turns it on |
| Q23 | 7 | Who helps with a heavy object? | Actors standing still beside it and facing it; their strength is added |
| Q24 | 7 | Weight of a chain | That of its heaviest object; `SetMaxPushChain` already limits the length |
| Q25 | 7 | Events on special cells | Push events carry the floor tag in `kind`; no extra registry |
| Q26 | 7 | May a helper push from the side? | Yes: only the pusher's cell is behind the object, so helpers stand beside it |
| Q27 | 7 | Where do helpers count? | Around the first object of a chain only |
| Q28 | 8 | What is saved? | State only (cells, facing, step in progress, locks, scripts, pause); the client re-adds definitions, then loads |
| Q29 | 8 | Keys and interactions after a load | Dropped |
| Q19 | 5 | Order of targets | Facing cells nearest first, then own cell; on a cell: priority, then lowest id |
