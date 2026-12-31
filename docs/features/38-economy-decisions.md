# 38 Economy system: questions, answers and progress

Claude answered each question with its recommended answer while the user was away. The user then went through all 17:
the answers below are the ones in force.

## Questions

| # | Question | Answer used | Why |
|---|---|---|---|
| Q1 | Are ticks enough for timestamps? What is one tick in the game? | ticks only; one campaign node | deterministic, testable |
| Q2 | Tax on the price before or after discounts? | after | the buyer is taxed on what they pay |
| Q3 | Short path first, or all phases in order? | all phases in order | the user asked for every phase |
| Q4 | Base branches? | `master` (DLL), `develop` (game) | the branches in use |
| Q5 | Work where? | own git worktrees under `.claude/worktrees/economy`, removed after `feature/economy` is merged | other models work in the main checkouts |
| Q6 | Where does the game get `Economy.dll` from? | a `dist` inside the worktree until the merge; then the shared `BattlefieldCpp/dist` | installing into the shared one earlier would change what other work builds against |
| Q7 | Seven Haiku reviewers per phase? | seven from now on (a final full run was done); phases E1b to E10 had two that split the seven questions | the user's choice |
| Q8 | Where do min and max balances apply? | to the account total; one storage cannot be negative unless the resource may be | several storages must not evade a maximum |
| Q9 | What does a partial transaction do? | **changed:** costs are paid as far as they can be; every reward is cut to the paid share of the least paid cost, rounded down | a full reward for part of the price gave things away |
| Q10 | Does spending draw from all storages? | no, from the one named (an account id is its default storage) | predictable; `Move` gathers resources |
| Q11 | Can a "must hold" requirement be met in part? | no, it refuses even a partial exchange, and must still be held after paying | it is a condition, not a cost |
| Q12 | How does demand price a trade of many units? | each unit at its own demand step; at most 100,000 units per trade; a merchant never pays more for a unit than it asks | one price for the whole trade let a buy and sell-back make money, forever |
| Q13 | May discounts take a price below what the merchant pays back? | **changed:** no; the floor is what selling the goods back would pay, or the line's `min` if higher | buying at a discount and selling back made money without limit |
| Q14 | Does the DLL report every changed record? | **changed:** no list of changes, but `Export(afterId)` copies only the newer history; the game compares the other records and writes what differs | the history copy was the cost that grows; full change tracking could lose data through a missed mark |
| Q15 | How does a loan accrue? | at each period: a penalty if the previous installment is short, then interest; repayment pays penalty, interest, principal | matches the plan's order |
| Q16 | How is the economy stored in the save? | the DLL turns its state into rows (`kind`, `key`, `data` text; `Economy/Rows.h`); the game keeps them in one table `econ_record(book_id, kind, key, data)`, new ledger rows appended, the other rows written when they differ | instead of the plan's eleven tables: one serializer, tested in the DLL, and the game needs no code per record type |
| Q17 | How did the game's money move? | the economy holds it (`funds` of `company`); the attribute `funds` stays as a copy; rewards, gifts and hires carry a request key | old saves carry over and no existing money test had to change |

## Changes to existing tests (approved)

| File, test | Before → after | Why |
|---|---|---|
| `EconomyTransactionTests.cpp`, `RecordIdsAreUniqueTest` (E2) | `loaded.GetHistory()[2]` → `loaded.GetHistory()[1]` | wrong row: record 3 is the transfer of 4, the grant of 100 is record 2. Approved and applied on 2026-12-22 |

Approved on 2026-12-22: `EconomyMarketTests.cpp`, `RoundTripsNeverGainTest` (E4) gives the merchant 10,000 coins before
the second half and checks that each sale there succeeds. The merchant held too little, so the sale was refused.

Approved on 2026-12-31, for Q13: `EconomyMarketTests.cpp`, `DiscountsTest`: with a 100% discount and with a fixed
discount of 99, the expected price 0 → 4, what that merchant pays back.

Also approved for the rest of this run: fixing mistakes in tests Claude writes itself that are not merged yet. Each one
is listed here.

* `EconomyRecordTests.cpp`, `CorruptDataDetectedTest` (E7): a helper's parameter was `const TCHAR*`, which does not
  compile with this test shim; now `const char*`.

## Progress

Worktrees: `.claude/worktrees/economy` in both repos. Branch per phase `feature/economy-<phase>`, merged `--no-ff` into
`feature/economy`. Commit order per phase: cmake, cpp, test, then docs as `feature`.
Build: `cmake --build build --config Debug`, tests `build/bin/Debug/BattlefieldTestRunner.exe --quiet` (346 before).

| Phase | State |
|---|---|
| E1 | merged, 369 tests pass |
| E1b | merged, 375 tests pass |
| E2 | merged, 395 tests pass |
| E3 | merged, 407 tests pass |
| E4 | merged, 419 tests pass |
| E5, E5b | merged, 432 tests pass |
| E6, E7 | merged, 442 tests pass |
| E8, DLL part | merged, 443 tests pass, version 1.5.0, installed in the worktree's `dist` (`cmake --install build --config Debug --prefix dist`, and Release) |
| E8, game part | **done on `feature/economy-e8`, not merged**: waits for a yes to update the table and statement counts in old tests (`Tests/SaveTests.cpp`, `scripts/tests/saves_test.lua`). 12 new tests pass. Review: fixed a stale cache after reading another slot; not changed: "a book with every record removed reads as absent" cannot happen (the meta rows stay). Set up in `BattlefieldGame/.claude/worktrees/economy` (branch `feature/economy`, from `develop`). Configure with `-DBattlefield_DIR=<DLL worktree>/dist/lib/cmake/Battlefield` and the matching `Economy_DIR`. Table `econ_record` in `scripts/data/saves.lua`; a store class in `Core/Private` using `EconomyRows`; tests S1-S10 |
| E9, E10 | then: `scripts/data/economy.lua`, `bf.economy.*` (L1-L6); `funds` and barracks move (M1-M4), both manuals |

**E8 game design** (`Core/Private`): `scripts/data/saves.lua` gets the table `econ_record` (`book_id`, `kind`, `key` as the
primary key, `data`) with `upsert_economy` and `select_economy`; no schema version change. `FSaveSession::RecordGroup`
queues several rows and only then checks the 50-row auto flush, so a group is one SQLite transaction; a dropped-row
counter makes the next save rewrite the whole book. There is no delete statement, so a removed record is written with
empty `data` and skipped on load. `FEconomyStore` keeps what it last wrote, so a save queues only changed rows and new
ledger rows (`EconomyRows::Write(state, lastId)`). Loading reads the rows without the 1,000-row limit of scripts.

**E8, approved by the user:** `Tests/SaveTests.cpp` and `scripts/tests/saves_test.lua`: 11 → 12 tables and 25 → 27
statements (the new `econ_record`, `upsert_economy`, `select_economy`; the name added to the Lua test's list), and the
version 1 reset now drops "all tables minus 3" (still 9). The Lua test's title still says "eleven tables".

**Game phases:** E8, E9 and E10 are merged into `feature/economy` of `BattlefieldGame`; 62 of 62 test programs pass.

**Known limits:** if the game crashes after a hire's charge is written but before the roster row, hiring again is free of
charge but the screen still asks for enough funds; a reward is paid once per node in a campaign, also when a defeat route
leads to winning the node again.

## Review findings

Findings the Haiku reviewers raised, checked in the code.

| Phase | Fixed | Not done, and why |
|---|---|---|
| E1 | import with bad ids; `Notify` out of bounds; `UpdateResource` re-enabled a resource; request keys untested; checked net values applied; warning pragma scoped; `ECONOMY_STATIC` removed; small cleanups | full import validation (E7); ledger archiving (out of scope); `Export` copies the ledger (change notices come in E7); fields unused until later phases |
| E1b | `GetBalances` and `GetStorages` visit only the account's own data; shared-room test added | "move into itself loses goods": already refused (test added); migrating E1 saves: none exist |
| E3 | limits netted an exchange's two sides; period limits re-read the whole period each time; comments | each type has its own fee (an exchange is not a transfer); `Adjust` trusts its caller (documented); rates and fees are validated on import in E7; a refused correction or conversion may still create its empty system account |
| E4 | buy then sell-back made money with demand pricing; refunds re-read the customer's history; unchecked customer storage | indexing discounts and prices; fixed discounts count once per trade; overflow saturates before the final check |
| E5 | none needed | a movement with no region is not in a regional ban (callers pass the context); at most 1000 catch-up runs per schedule; debt is not capped; "catch-up records get the wrong tick" is not the case |
| E8 | reading another slot left the run's save cache stale | every record removed reading as "absent" (cannot happen) |
| E9 | tax type defaulted, duplicate tax allowed, empty `kind` accepted; a second `open` could drop unsaved changes | a bad argument leaks a little memory (Lua built as C); a failed save retries each frame |
| E10 | a refused payment was silent (now logged) | a failed Continue keeps the economy open (keyed opening, no double pay); a reload of the scripts hides the money until Continue (not checked) |
| Final (seven reviewers) | unsaved money dropped on a failed save; unknown loan resource threw; keyed transfer refused by a later rule; schedule debts wiped by a new revision; a fee refused a whole partial exchange; `transfer` offered as a tax | the reviewers' merge items (at merge), test gaps, failed-save back-off, market seed never set, duplicated helpers, long functions |
| E6, E7 | repaying a full lender took money without paying the debt off; loan terms unchecked on load; signed overflow in one test of debt; includes | saves without a record hash (none exist); a penalty repeats each period the shortfall lasts (that is the rule) |
| E2 | "keep" met by already spent goods; source cap doubled by two lines; hash counts; history paging; `Earn` under one lock; includes; hashing moved out of `ExchangeLocked` | exchange ignores the overflow policy (`partial` governs it); an empty exchange succeeds without a record; `Greater` is used by E3; more splitting of `ExchangeLocked`; caching account totals |
