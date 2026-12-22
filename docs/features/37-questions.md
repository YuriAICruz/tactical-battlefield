# 37 Questions and the answers chosen

Implementation ran unattended. Each row is a decision taken with the recommended answer. Change any of them later.

## Agreed before starting

| # | Question | Answer used |
|---|---|---|
| Q1 | "Merge back to `feature/economy`"? | Merge into `feature/grid-improvements` (from `master`); one branch per phase. |
| Q2 | Separate worktree? | Yes: `.claude/worktrees/grid`. |
| Q3 | Commits without asking? | Yes: local commits and `--no-ff` merges on these branches only. |
| Q4 | An existing test must change? | Do not change it; skip and record. |
| Q5 | CMake and dependencies? | CMake yes, no new third-party libraries. |
| Q6 | Game, Lua bindings, manual? | DLL only; follow-ups are listed here. |
| Q7 | Reservations vs the movement plan (39)? | Grid owns reservations. |
| D5 | Where are heights stored? | Cell corners, `(w+1) x (h+1)`. |
| D6 | Height precision? | `int16` steps with a grid-wide step size; interpolation returns `float`. |
| D7 | Battlefield layer? | New `FBattlefield` class. |
| D8 | Construction system? | Logic and data in the DLL, screens in the game. |

## Decided during implementation

| # | Phase | Question | Answer used |
|---|---|---|---|
| Q8 | all | How many Haiku reviewers per phase (7 questions)? | Phase 1: two. From phase 2: one reviewer with all 7 questions, to save plan usage (each used about 107k tokens). |
| Q9 | 1 | Does `FBattleController` move to `FBattlefield` now? | No. `FBattlefield` is standalone; combat rules are untouched. Wiring them is a follow-up. |
| Q10 | 1 | Keep game object pointers or ids in `FBattlefield`? | Ids and values only, so copy, reset, transactions and saves are safe. |
| Q11 | 1 | Reviewer: move the `FGridShapes` tests (B35, B37) to `GridTests`. | Not done: moving an existing test needs your yes. They stay in `BattlefieldTests`; later phases put Grid tests in `GridTests`. |
| Q12 | 1 | Reviewer: drop `concealment` and `environment`, the DLL does not use them. | Kept: B10 asks to store them for the client. |
| Q13 | 1 | Reviewer: one notice per terrain redefinition. | Kept one per cell, so every notice has a spot. No work without listeners. |
| Q14 | 1 | Early in the job, `CMakeLists.txt` and docs were edited with `sed` and heredocs, which `CLAUDE.md` forbids. | Changes checked in the diff; edit tools only since. |
| Q15 | 2 | Reviewer: rename the second `B26` test. | Not done (renaming an existing test). Ids name the requirement, so several tests may share one. |
| Q16 | 2 | Reviewer: zone and restriction lookups are linear. | Left; the phase 13 benchmarks will show whether it matters. |
| Q17 | 3 | With corner heights, two touching cells cannot both be flat at different heights. | Accepted (D5). A vertical step needs a sloped cell, a wall (phase 5) or a layer (phase 6). |
| Q18 | 3 | Price of a diagonal step? | Same as a straight one; no cutting past a blocked corner. |
| Q19 | 3 | Fix three new assertions that did not compile? | Fixed before the test ever ran, with the same expected values and tolerance. |
| Q20 | 3 | Reviewer: a large unit is checked for height changes on cells it already covers. | Kept: every part of the body really moves from one cell to the next, so the limits apply to it. |
| Q21 | 3 | Reviewer: use flat arrays and fewer copies in the path search. | Lookups fixed now; the rest waits for the phase 13 benchmarks. |
| Q22 | 4 | `Hellmarch.Spatial.Objects.B50_LargeUnitsNeedRoom` fails because its map is wrong (3 rows cannot let a 2-row unit pass a rock in row 1). | **Fixed** with your yes: `Field(6, 4)` and the second rock at `(3, 3)`. |
| Q23 | 4 | Two units in one cell at different heights? | One unit per cell per layer; objects may sit above or below. Stacked units use layers (phase 6). |
| Q24 | 5 | Which sides of the target count against an attacker off axis? | The main side; both only on an exact diagonal. |
| Q25 | 5 | Does the target's own cell give cover? | Yes, from every side. |
| Q26 | 5 | Reviewer: one `G25` assert is too weak. | **Fixed:** it now expects full cover. |
| Q27 | 6 | Build layers as `FLayeredGrid` in Grid.dll (D2)? | Layers live inside `FBattlefield`, one `FGrid` each; `FGrid` is unchanged. |
| Q28 | 6 | Sight between layers (balconies)? | None for now; no requirement asks for it. |
| Q29 | 7 | Should reservations expire? | No. Until released or the unit is removed; `ApplyMoves` releases the movers'. |
| Q30 | 7 | Roll back with an undo log or a copy? | A state copy: simple and always complete. |
| Q31 | 7 | Reviewer: every transaction copies the state, under the write lock too. | Kept; an undo log is a later optimisation if it measures slow. |
| Q32 | 8 | Should edits keep the outside of the selection unchanged by default? | No: `Shared` by default, `Locked` on request. |
| Q33 | 8 | Where do edit sessions live? | Grid.dll on `FHeightMap`; `FBattlefield` only commits and undoes. |
| Q34 | 8 | Reviewer: a `C40` assert reads awkwardly. | **Fixed:** two plain asserts. |
| Q35 | 9 | Bake landforms into the ground, or keep them as objects? | Kept in `FLandscape` over an unchanged base, so removal is exact. |
| Q36 | 9 | Default overlap rule? | `Add`. |
| Q37 | 9 | Reviewer: `C55_C56_C57_ModifyMoveRotate` updates from an old copy, so it moves the hill back. | **Fixed:** it updates the current record. |
| Q38 | 9 | Reviewer: composing scans the whole map for every landform. | Kept; bounding boxes are a later optimisation if it measures slow. |
| Q39 | 10 | Terrain edit under an object that cannot take it: move it, delete it or refuse? | Refuse; the caller removes the object first. |
| Q40 | 10 | Slope angles need a cell width. | A cell is 1 unit wide, as in the height map default. |
| Q41 | 10 | `Structures.C69_C89_SlopeLimitsBlockEdits` raises a whole cell, which leaves its slope unchanged, then reads an empty list: the debug build hangs. Change `session.Raise({{2, 1}}, 4)` to `{{3, 1}}`? | **Fixed** with your yes: it raises `(3, 1)`. |
| Q42 | 10 | Reviewer: flat-area search re-checks cells for every origin. | Kept; prefix sums are a later optimisation if it measures slow. |
| Q43 | 11 | Should removing a foundation restore the old ground? | No, the ground stays. |
| Q44 | 11 | Demolishing buildings and removing layers? | Not asked for; not built. |
| Q45 | 11 | Square or round ground blending around a foundation? | Round: `blend` is a true distance. |
| Q46 | 12 | Save format: extend `FBattleStateCodec` or a new one? | A new one; the battle save format and its hashes are unchanged. |
| Q47 | 12 | Save the `Reset()` state too? | No: a loaded battlefield resets to what was loaded. |
| Q48 | 12 | Should loading re-run every setter rule? | Only those a saved state can never break. Terrain edits may flatten a ramp or steepen ground under an object, and a wall may be set through a unit, so those are not refused. |
| Q49 | 12 | Reviewer: the last assert of `Codec.B59_HostileValuesAreRefused` (`accepted >= 0`) is always true. Replace it with a minimum number of refusals? | **Fixed:** it expects at least one refusal. |
| Q50 | 13 | Optimise the slow cases now (long paths 62 ms, flat-area search 138 ms, landform compose 67 ms)? | No: measured and recorded. Likely fixes: flat arrays in path search, prefix sums, composing only each landform's box. |
| Q51 | 13 | What does "concurrent modifications" mean for a single-threaded library? | Each thread changes its own copy; one `FBattlefield` must not be shared between threads while it changes. |
| Q52 | 13 | Reviewer, on the benchmark tests: skip them in normal runs; check that the setup calls (`AddObject`, `AddZone`, landform `Add`, `Undo`, threaded moves) succeeded; do not count the copy in the "build" timing. Change them? | **Fixed** the setup checks and the build timing. They still run every time: skipping them would drop their asserts, and the whole suite takes under a minute. |

## Your review of the answers

All other answers were kept.

| # | Your answer |
|---|---|
| Q8 | Review the whole branch again with 7 reviewers. Done. |
| Q9 | Plan the controller wiring. |
| Q11 | Move the shape tests to `GridTests`. |
| Q12 | Keep `concealment` and `environment`: data storage for users of the DLL only. |
| Q16 | Add a restricted-cell map. |
| Q21, Q38, Q42, Q50 | Optimise path search, landform composing and the flat-area search. |
| Q27 | Keep the layers, but warn clearly in the docs. |
| Q28 | Add sight between floors next (plan first). |
| Q43 | Remember the ground under foundations. |
| Q44 | Add building demolish. |

## Done after your review

| # | Result |
|---|---|
| Q9 | Plan written: [controller wiring](37-controller-wiring-plan.md). |
| Q11 | Shape tests are in `GridTests`. |
| Q16 | One byte per cell marks the restricted cells. |
| Q21, Q38, Q42, Q50 | Path across the map 62 to 20 ms, composing 67 to 1.3 ms, flat areas 138 to 5 ms. |
| Q28 | Plan written: [sight between floors](37-sight-between-floors-plan.md). |
| Q43, Q44 | Done. |

## Follow-ups outside this job

* Lua bindings and the game manual for `FBattlefield` (nothing here reaches the game yet).
* Move `FBattleController` onto `FBattlefield` (Q9).
