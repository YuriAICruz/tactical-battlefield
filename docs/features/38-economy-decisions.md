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

| Q7 | Seven Haiku reviewers per phase? | seven for E1; from E1b two reviewers that split the seven questions | a full run used about 440,000 reviewer tokens, too much for eleven phases on this plan |
| Q8 | Where do min and max balances apply? | to the account total; one storage cannot be negative unless the resource may be | several storages must not evade a maximum |
| Q9 | What does a partial transaction do? | each line is applied as far as it can be, independently | the caller asks for it explicitly |
| Q10 | Does spending draw from all storages? | no, from the one named (an account id is its default storage) | predictable; `Move` gathers resources |

## Waiting for your yes: test changes

| File, test | Before → after | Why |
|---|---|---|
| `EconomyTransactionTests.cpp`, `RecordIdsAreUniqueTest` (E2) | `loaded.GetHistory()[2]` → `loaded.GetHistory()[1]` | wrong row: record 3 is the transfer of 4, the grant of 100 is record 2. It fails today; T46 is covered by the added `RecordKeepsAmountTest` |

## Progress

Worktrees: `.claude/worktrees/economy` in both repos. Branch per phase `feature/economy-<phase>`, merged `--no-ff` into
`feature/economy`. Commit order per phase: cmake, cpp, test, then docs as `feature`.
Build: `cmake --build build --config Debug`, tests `build/bin/Debug/BattlefieldTestRunner.exe --quiet` (346 before).

| Phase | State |
|---|---|
| E1 | merged, 369 tests pass |
| E1b | merged, 375 tests pass |
| E2 | next: `AdvanceTo`, sources + Earn/Spend/Transfer (check `transferable`), history filters, multi-resource trade (alternatives, percent costs, partial), concurrency test. Then E3, E4, E5, E5b, E6, E7, E8-E10 as in the plan |

## Review findings

Findings the Haiku reviewers raised, checked in the code.

| Phase | Fixed | Not done, and why |
|---|---|---|
| E1 | import with bad ids; `Notify` out of bounds; `UpdateResource` re-enabled a resource; request keys untested; checked net values applied; warning pragma scoped; `ECONOMY_STATIC` removed; small cleanups | full import validation (E7); ledger archiving (out of scope); `Export` copies the ledger (change notices come in E7); fields unused until later phases |
| E1b | `GetBalances` and `GetStorages` visit only the account's own data; shared-room test added | "move into itself loses goods": already refused (test added); migrating E1 saves: none exist |
