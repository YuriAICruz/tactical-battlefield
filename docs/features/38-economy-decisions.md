# 38 Economy system: questions, answers and progress

Claude answered each question with its recommended answer while the user was away. Change any of them and say so.

## Questions

| # | Question | Answer used | Why |
|---|---|---|---|
| Q1 | Are ticks enough for timestamps? What is one tick in the game? | ticks only; one campaign node | deterministic, testable |
| Q2 | Tax on the price before or after discounts? | after | the buyer is taxed on what they pay |
| Q3 | Short path first, or all phases in order? | all phases in order | the user asked for every phase |
| Q4 | Base branches? | `master` (DLL), `develop` (game) | the branches in use |
| Q5 | Work where? | own git worktrees under `.claude/worktrees/economy` | other models work in the main checkouts |
| Q6 | Where does the game get `Economy.dll` from? | a `dist` inside this worktree, not the shared `BattlefieldCpp/dist` | installing into the shared one would change what other work builds against |

## Progress

| Phase | State |
|---|---|
| E1 | in progress |

## Review findings

Findings the Haiku reviewers raised, checked in the code. Only confirmed ones are listed with a fix.
