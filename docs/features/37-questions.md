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

## Follow-ups outside this job

* Lua bindings and the game manual for `FBattlefield` (nothing here reaches the game yet).
* Move `FBattleController` onto `FBattlefield` (Q9).
