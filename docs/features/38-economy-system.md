# 38 Economy system

Status: **built** (phases E1 to E10). This file is the plan; where the result differs, the
[decisions](38-economy-decisions.md) say so and win (notably Q14 and Q16: one `econ_record` table instead of eleven).
The library is described in [economy.md](../economy.md).

`T1` to `T130` are the expected tests, numbered as they were given (two lists: 1-80 and 81-130).

## Where things stand

| Fact | Where |
|---|---|
| The DLL has no economy | `Battlefield/`, `Grid/` |
| The game has one money value, `funds`: a campaign attribute, paid by `reward` and `give`, spent in the barracks | `BattlefieldGame`: `scripts/rules/campaign_driver.lua`, `scripts/rules/recruit.lua`, feature 32 (P8) |
| Campaign attributes are `int32` | `Core/Campaign.h` |
| The sequel design describes an **allocation** economy (metal, food, fuel held by buildings and troops) | `BattlefieldGame`: `docs/hellmarch-zero/design.md` §9, §12 |

The 80 tests describe a money economy (merchants, loans, markets). They do not describe allocation. This plan covers
the 80 tests. Allocation is not in it; resources are registered so that it can be added later.

## Design

### Everything is a resource

There is one concept, the **resource**, and it is defined by data. Coins, wood, stone, food and reputation differ only in
their definition. The DLL has no money type and no built-in resource, and no code checks for a particular id or kind.
Where a test says *currency*, it means any resource.

| Setting of a definition | Coins | Wood | Food | Reputation |
|---|---|---|---|---|
| kind (a label only) | monetary | physical | physical | abstract |
| minimum balance | 0 | 0 | 0 | -100 |
| maximum balance | none | none | none | 100 |
| weight and volume | none | yes | yes | none |
| `transferable` (between accounts) | yes | yes | yes | no |
| `tradable` (buy, sell, price) | yes | yes | yes | no |
| `convertible` (needs `value`) | yes | yes | no | no |

A new resource needs a new entry in Lua and no code. Behavior comes from the settings, never from the name or the kind.
The flags limit what players and traders do; earning and spending from a configured source are always possible.
Reputation with several factions is several resources (`reputation_militia`, `reputation_church`).

A new library, **`Economy.dll`** (folder `Economy/`), built like `Grid.dll`: generic mechanics, no game rules, no
dependency on `Battlefield.dll`. Names, prices and rates come from the client.

```plantuml
@startuml
title Economy.dll
class FEconomy <<facade, one mutex>>
class FResourceRegistry
class FAccounts
class FLedger <<append only>>
class FPricing <<merchants and market>>
class FScheduler <<recurring, wages>>
class FLoans
class FEconomyRecords <<rows in and out>>
FEconomy *-- FResourceRegistry
FEconomy *-- FAccounts
FEconomy *-- FLedger
FEconomy *-- FPricing
FEconomy *-- FScheduler
FEconomy *-- FLoans
FEconomy ..> FEconomyRecords
@enduml
```

### One way to move resources

Every operation (earn, transfer, purchase, refund, wage, loan, conversion, admin change) builds a list of **postings**
(storage, resource, signed amount) and hands it to one private `Post` function. This is where atomicity, limits,
freezing, overflow, duplicate requests and the ledger are handled, once.

```plantuml
@startuml
title Post
participant Operation as O
participant "FEconomy::Post" as P
participant FAccounts as A
participant FLedger as L
O -> P : request key + postings
P -> P : lock
alt key already used with the same request
  P --> O : the first result, nothing changes
else key used with another request
  P --> O : refused
else
  P -> A : check all (accounts, resources, frozen, limits, balance, overflow)
  alt any check fails
    P --> O : error code, nothing changes
  else all pass
    P -> A : apply all
    P -> L : append one record
    P --> O : transaction id
  end
end
P -> P : unlock, then run callbacks
@enduml
```

**Invariant:** for each resource, the sum of all balances is always 0. Resources enter and leave only through system
accounts (`mint`, `sink`, `exchange`, `admin`), which may go negative. Tests check this after every kind of operation.

### Decisions

| Topic | Choice | Why |
|---|---|---|
| Amounts | `int64` in the smallest unit; each resource has 0 to 9 decimals. No `float` | exact and deterministic |
| Rates | integers in basis points (1% = 100), one portable 128-bit multiply-divide helper, stated rounding per operation | no overflow in the middle, same result on every compiler |
| Time | a simulation tick given by the client (`AdvanceTo`). No wall clock. "Timestamp" and "date range" mean ticks | deterministic, testable |
| Randomness | market noise is a function of (seed, item, period) | same input, same price, also after a load |
| Threads | one mutex on `FEconomy`; queries return copies | simple and correct; finer locks only if the benchmark asks |
| Errors | result codes, no exceptions across the DLL | matches the current API style |
| Default configuration | no resources, system accounts only, no tax, no fee; a new definition has 0 decimals and minimum 0 | the game's `funds` is one entry in its Lua data |
| Removing a resource | refused while a balance is not 0, or a schedule, loan, price or rate uses it. A removed one stays as "retired" | old ledger records stay readable |
| Price order | market price → percent discounts → fixed discounts → minimum price → tax. Fees are set per transaction type | one documented order |
| Refund | full or partial, never more than what is left to refund; refused if the merchant cannot pay | no double refund |
| Ledger | no edit or delete function; records are chained by a hash | accidental damage is detected. It is **not** protection against someone who edits the save on purpose |
| Storage | the DLL gives and takes plain records, one type per table; `Import()` checks everything, then applies all or nothing; every commit reports its changed records | the DLL writes no files and knows no SQL or Lua; the game stores the records in SQLite |

### Configurable policies

| Case | Options |
|---|---|
| Missed scheduled payment | run all, run once, skip (with a cap on catch-up runs) |
| Unpaid wage or expense | skip, pay part, record as debt |
| Loan | principal, rate per period, period length, number of payments, simple or compound, late penalty |
| Loan repayment order | penalty, interest, principal |
| Frozen account | blocks outgoing (default), incoming, or both |
| Incoming goods over capacity | refuse all, take what fits and leave the rest at the source, or discard the rest to `sink` |

### Definitions, storage and requirements

| Topic | Choice |
|---|---|
| Resource definition | id (never changes), singular and plural name, description, icon id, category text, **kind** (physical, abstract, collectible, monetary), decimals, minimum and maximum balance, weight and volume per unit, `transferable`, `tradable`, `convertible`, enabled flag, value |
| Disabled resource | balances are kept and visible; no operation may use it |
| Plugins | they register through the same public calls or from Lua; the DLL loads no plugin files |
| Storage | an account owns one or more **storages** (inventories, warehouses); it has a default one. A balance belongs to (storage, resource). World deposits are storages of a `world` account |
| Capacity | per storage: by resource or category, in units, weight or volume |
| Price | a list of (resource, quantity), so any resource can pay, including several at once |
| Requirement | a list of needs, all required. Each need has one or more alternatives, and each alternative is one or more (resource, quantity) pairs. The caller picks one, or the first that can be paid in listed order |
| Cost | a fixed quantity, or a percentage of the current balance (rounded up) |
| Partial | only when the request asks for it; what is applied is still atomic |
| Context | a request may name a region, faction and establishment (opaque ids). Rules can require them |
| Availability | a resource can be switched off for a place by an event, for a time or until restored |

**Conversion cannot create value.** Every convertible resource has an integer reference `value`. A rate from A to B is
accepted only if it gives at most `value(A) / value(B)`, checked exactly, also when a rate changes during play.
Results round down and fees are never negative. So no chain of conversions can end with more than it started with.
This does not cover merchants: buying cheap from one and selling dear to another is trade.

```plantuml
@startuml
title Where goods are
class FAccount
class FStorage <<capacity>>
class FBalance
class FResourceDef
FAccount "1" *-- "1..*" FStorage
FStorage "1" *-- "*" FBalance
FBalance --> FResourceDef
@enduml
```

## Phases

Each phase is one branch, is reviewed before the next one starts, and ships its tests, docs and commits.

```plantuml
@startuml
title Phase order
[*] --> E1
E1 --> E1b
E1b --> E2
E2 --> E3
E3 --> E4
E3 --> E5
E3 --> E6
E4 --> E5b
E5 --> E5b
E5b --> E7
E6 --> E7
E7 --> E8
E8 --> E9
E9 --> E10
@enduml
```

| Phase | Content | Tests | Size |
|---|---|---|---|
| E1 | Library, resource definitions, accounts, balances | T1-T10, T75, T81-T95 | L |
| E1b | Storages, capacity, weight and volume | T96-T100 | M |
| E2 | `Post`, transfers, ledger, queries, multi-resource | T11-T20, T41-T50, T101-T110 | L |
| E3 | Freeze, limits, fees, admin changes, conversion | T65-T74, T111-T120 | L |
| E4 | Merchants, purchases, refunds, market prices | T21-T40 | L |
| E5 | Scheduler, recurring events, wages | T51-T59, T76 | L |
| E5b | Resources, deposits, trading, restrictions | T121-T130 | L |
| E6 | Loans, interest, penalties | T60-T64 | M |
| E7 | Records in and out, integrity, benchmark | T77-T80 | M |
| E8 | SQLite storage (`BattlefieldGame`) | S1-S10 | L |
| E9 | Lua configuration and bindings (`BattlefieldGame`) | L1-L6 | M |
| E10 | `funds` and the barracks move to the economy (`BattlefieldGame`) | M1-M4 | M |

## Tests

They live in `BattlefieldTests/Private/Tests` (the repo rule), suite `Hellmarch.Battlefield.Economy.*`, one file per
phase. Each gets at least the test below, plus edge and error cases. Each is shown to fail when the behavior is broken.

### E1 Resources and accounts

`X1` is an extra test for the generic rule.

| T | Test | Checks |
|---|---|---|
| 1 | `DefaultConfiguration` | the default table above |
| 2 | `MultipleResources` | two resources, balances do not mix |
| 3 | `RegisterResource` | new id is usable |
| 4 | `DuplicateResourceRejected` | error, first definition unchanged |
| 5 | `RemoveUnusedResource` | removed, id cannot be used |
| 6 | `RemoveUsedResourceRefused` | balance, schedule, loan, price and rate each block it (later phases add their case) |
| 7 | `BalancesStartAtZero` | and at a configured opening amount, posted from `mint` |
| 8 | `NegativeOnlyWhenPermitted` | refused by default (minimum 0), allowed by a negative minimum |
| 9 | `LargeBalances` | near `int64` limits; overflow is refused, not wrapped |
| 10 | `ResourcePrecision` | 0, 2 and 9 decimals; format, parse, too many decimals refused |
| 75 | `NpcAccounts` | owner kind NPC behaves like any account |
| X1 | `NoSpecialResources` | coins, wood, stone, food and reputation, defined only by data, go through the same operations; renaming ids changes nothing; each flag is obeyed |
| 81 | `IndependentResourceTypes` | several kinds, each with its own settings |
| 82 | `RegisterAtRuntime` | after other operations have run; kept by export and import |
| 83 | `IdIsIndependentOfName` | two may share a name; renaming keeps the id and balances |
| 84 | `ResourceMetadata` | name, description, icon, category |
| 85 | `SingularAndPluralNames` | chosen by amount (1 is singular) |
| 86 | `ResourceKinds` | the four kinds; a kind changes no behavior |
| 87 | `IntegerOrDecimalQuantities` | a fraction of an integer resource is refused |
| 88 | `MinimumAndMaximumBalance` | both ends, on every operation; bad bounds refused |
| 89 | `EnableAndDisable` | one disabled, the others work; balance is kept |
| 90 | `ExternalRegistration` | a client outside the library registers and uses one |
| 91 | `AccountHoldsManyResources` | |
| 92 | `ZeroOrMoreOfEach` | a never used resource reads 0 |
| 93 | `BalancesAreIndependent` | |
| 94 | `AddingWoodKeepsStone` | |
| 95 | `RemovingCoinsKeepsFood` | |

### E1b Storage

| T | Test | Checks |
|---|---|---|
| 96 | `CapacityPerResourcePerAccount` | two accounts, different limits |
| 97 | `WeightAndVolume` | totals follow the amounts; overflow refused |
| 98 | `LimitsByResourceAndCategory` | the strictest one applies |
| 99 | `OverCapacityFollowsPolicy` | refuse, partial, discard |
| 100 | `MultipleStorages` | amounts per storage and the account total; move between them |

### E2 Transfers and ledger

| T | Test | Checks |
|---|---|---|
| 11 | `EarnFromSource` | only a configured source; amount posted from `mint` |
| 12 | `Spend` | balance to `sink` |
| 13 | `ReceiveFromEntity` | player receives from NPC and merchant |
| 14 | `TransferBetweenAccounts` | both sides change |
| 15 | `TransferIsAtomic` | a multi-posting failing on the last one changes nothing |
| 16 | `TransferInsufficientFunds` | error, no record |
| 17 | `TransferInvalidAccount` | unknown, empty, same account |
| 18 | `TransferIncompatibleResource` | unknown, retired, not transferable, or not accepted by the receiver |
| 19 | `TransferCreatesRecord` | exactly one record |
| 20 | `ConcurrentTransfersStayConsistent` | many threads; sum stays 0, no negative balance |
| 41 | `LedgerRecordsEveryOperation` | each operation type appears |
| 42 | `RecordIdsAreUnique` | also after a load |
| 43 | `RecordHasTimestamp` | current tick |
| 44 | `RecordHasAccounts` | from and to |
| 45 | `RecordHasResource` | resource id |
| 46 | `RecordKeepsAmount` | unchanged by later price or rate changes |
| 47 | `HistoryByAccount` | order and both directions |
| 48 | `HistoryByType` | filter |
| 49 | `HistoryByTickRange` | inclusive bounds, empty range |
| 50 | `LedgerCannotBeModified` | queries return copies; changing a copy changes nothing |
| 101 | `RequiresSeveralResources` | all are taken |
| 102 | `RewardsSeveralResources` | all are given |
| 103 | `ConsumeAndRewardTogether` | one record |
| 104 | `MultiResourceIsAtomic` | a failing reward also keeps the costs |
| 105 | `OneMissingResourceFailsAll` | names what is missing |
| 106 | `PartialOnlyWhenConfigured` | applied and left amounts are reported |
| 107 | `MinimumQuantities` | must be held, not necessarily spent |
| 108 | `AlternativeResources` | chosen or first payable |
| 109 | `AlternativeCombinations` | pairs and groups; none payable is refused |
| 110 | `FixedAndPercentCosts` | rounding up, 0%, 100% |

### E3 Controls and conversion

| T | Test | Checks |
|---|---|---|
| 65 | `ResourceToCurrency` | configured pair only |
| 66 | `ConversionRate` | exact amounts and rounding |
| 67 | `ConversionKeepsConsistency` | atomic; sum 0; a round trip never creates value |
| 68 | `TransactionFees` | flat and percent, per type |
| 69 | `FeeDestinations` | split between accounts, remainder goes to the first |
| 70 | `AccountLimits` | per transaction and per period |
| 71 | `FreezeAndUnfreeze` | state changes are recorded |
| 72 | `FrozenAccountBlocked` | every operation that the freeze prohibits |
| 73 | `AdminAdjustment` | up and down |
| 74 | `AdminAdjustmentIsAudited` | actor and reason required and stored |
| 111 | `ExchangeAtConfiguredRate` | |
| 112 | `RatePerPair` | changing one pair keeps the others |
| 113 | `AsymmetricRates` | A to B is not the inverse of B to A |
| 114 | `ConversionFees` | to the fee destination |
| 115 | `ConversionRounding` | round down; a result of 0 is refused; the unused rest stays |
| 116 | `UnsupportedPairRejected` | |
| 117 | `ConversionOnlyAtAllowedPlaces` | by establishment and location |
| 118 | `DynamicRates` | a game condition changes the rate, within the value limit |
| 119 | `OneToOneConserves` | totals unchanged over many exchanges |
| 120 | `NoCircularExploit` | a profitable rate is refused; random chains never gain |

### E4 Purchases, merchants and market

| T | Test | Checks |
|---|---|---|
| 21 | `PurchaseSucceeds` | buyer pays, merchant receives |
| 22 | `PurchaseInsufficientFunds` | nothing changes, stock included |
| 23 | `PurchaseDeductsExactAmount` | price × quantity |
| 24 | `PurchaseTax` | to the tax account |
| 25 | `PurchaseDiscount` | configured discount applies |
| 26 | `PercentDiscount` | rounding, 0% and 100% |
| 27 | `FixedDiscount` | larger than the price |
| 28 | `DiscountRespectsMinimum` | stacked discounts too |
| 29 | `RefundRestoresAmount` | full and partial, tax and fee included; a second full refund is refused |
| 30 | `DuplicatePurchaseChargesOnce` | same request key, also from two threads |
| 31 | `MerchantBalancesAreIndependent` | |
| 32 | `MerchantReceivesRevenue` | net of tax |
| 33 | `MerchantPaysExpenses` | |
| 34 | `MerchantSetsPrices` | unlisted item cannot be bought |
| 35 | `PriceUpdateKeepsOldTransactions` | old records and refunds use the old price |
| 36 | `BuyAndSellPricesIndependent` | selling to the merchant |
| 37 | `SupplyAndDemandPricing` | buying raises, selling lowers |
| 38 | `PriceBounds` | clamp at minimum and maximum |
| 39 | `MarketFluctuatesOverTime` | ticks change the price |
| 40 | `MarketIsDeterministic` | two economies, same input, same prices |

### E5 Schedules and wages

| T | Test | Checks |
|---|---|---|
| 51 | `RecurringIncome` | every period |
| 52 | `RecurringExpense` | every period |
| 53 | `EventsRunAtTheirTick` | not before; same-tick order is by creation |
| 54 | `MissedEventsFollowPolicy` | each of the three policies |
| 55 | `PauseAndResume` | resume does not pay the paused periods unless configured |
| 56 | `CancelBeforeExecution` | |
| 57 | `ConfigurableWages` | amount, period, resource |
| 58 | `WagesGoToTheRightAccounts` | several workers, several employers |
| 59 | `UnpaidWagesFollowRules` | each of the three rules |
| 76 | `NpcEconomyRunsWithoutPlayer` | only ticks advance; NPC accounts earn and pay |

### E5b Resources and world

The DLL has no crafting or production system. These tests stand in for one and use the calls it would use.

| T | Test | Checks |
|---|---|---|
| 121 | `CraftingConsumes` | a cost goes to `sink`, atomically |
| 122 | `ProductionRewards` | an output comes from `mint`, capacity applies |
| 123 | `GatherFromWorld` | moves from a deposit to a storage |
| 124 | `DepositsDeplete` | never below 0; an empty one refuses |
| 125 | `DepositsRegenerate` | rate, period, maximum; uses the E5 scheduler |
| 126 | `TradeBetweenEntities` | player, NPC and establishment, goods and payment in one record |
| 127 | `ValueDependsOnTrader` | two traders, two prices |
| 128 | `RestrictedResources` | by region, faction, establishment |
| 129 | `EventsMakeUnavailable` | off and back on |
| 130 | `ConsistentEverywhere` | many random moves between inventories, establishments, accounts and deposits: every sum stays 0 |

### E6 Loans

| T | Test | Checks |
|---|---|---|
| 60 | `CreateLoan` | principal moves, terms stored |
| 61 | `RepaymentReducesDebt` | order; overpayment refused |
| 62 | `InterestFollowsRate` | exact values, simple and compound |
| 63 | `OverdueLoanPenalty` | once per missed period |
| 64 | `DebtIsNotDuplicated` | repeated create, repay and tick with the same key or tick |

### E7 Persistence and scale

In the DLL these use records in memory. E8 repeats T77, T78 and T80 with a real SQLite file.

| T | Test | Checks |
|---|---|---|
| 77 | `SurvivesRestart` | export, destroy, new object, import: same balances, records, keys, schedules, loans |
| 78 | `CorruptDataDetected` | missing record, changed value, broken hash chain, unknown version, sum not 0: refused, object unchanged |
| 79 | `LargeVolume` | 100,000 transactions; the last 10,000 take at most 3× the first 10,000 |
| 80 | `SaveLoadCyclesStayConsistent` | 100 cycles with operations between; same records as a run with no reload |

## Save system and Lua integration (E8 to E10, `BattlefieldGame`)

All economy data is in the save's SQLite file. Lua says what the economy contains and where it is stored.

```plantuml
@startuml
title Who talks to whom
component "data/economy.lua\nwhat exists: resources, prices, rules" as CFG
component "data/saves.lua\ntables and statements" as SQLDEF
component "rules/*.lua\nbf.economy.*" as RULES
component "Core: FEconomyStore <<new>>\nrecords <-> statements" as ADAPT
component "Economy.dll\nno Lua, no SQL" as ECO
component "FSaveSession\nand SaveStore" as SAVE
database "<slot>.sqlite" as DB
CFG --> ADAPT
RULES --> ECO : operations
SQLDEF --> SAVE
ECO --> ADAPT : changed records
ADAPT --> ECO : Import
ADAPT --> SAVE : write
SAVE --> DB
DB --> ADAPT : read
@enduml
```

### Where the data comes from

| Moment | What happens |
|---|---|
| New campaign | `data/economy.lua` is checked and written to the file |
| Continue | everything is read from the file; `economy.lua` does not overwrite it |
| `economy.lua` has a new id | it is added to the save |
| `economy.lua` has a higher `revision` | definitions (prices, rates, limits, schedules) are replaced; balances, history and loans are never replaced |
| Change during play | a `bf.economy` call, stored in the file |

So a balance change by the designer reaches old saves only when `revision` is raised. It also replaces prices that
changed during play; current market stock is kept.

```lua
-- scripts/data/economy.lua (shape only; the numbers are examples)
return {
  revision = 1,
  resources  = {
    funds      = { kind = "monetary", value = 1 },
    wood       = { kind = "physical", value = 3, weight = 2 },
    food       = { kind = "physical", weight = 1, convertible = false },
    reputation = { kind = "abstract", min = -100, max = 100,
                   transferable = false, tradable = false, convertible = false },
  },
  accounts   = { player = { kind = "player" },
                 quartermaster = { kind = "merchant" } },
  prices     = { quartermaster = { medkit = { pay = "funds", buy = 15, sell = 5, min = 5, max = 60 } } },
  taxes      = { purchase = { rate = 500, to = "treasury" } },   -- basis points
  schedules  = { pay = { every = 1, from = "treasury", to = "player", resource = "funds",
                         amount = 10, missed = "run_once" } },
  conversions = { wood = { to = "funds", num = 3, den = 1 } },
}
```

A mistake in the file (unknown id, a fraction, a negative rate) is reported when the game starts, naming the entry, as
`saves.lua` does.

### Tables (added in `saves.lua`)

All have `book_id`. A **book** is one campaign's economy. Its id is a campaign attribute, so a Continue (which makes a
new `run` row) keeps using the same book instead of copying the whole history.

| Table | Holds |
|---|---|
| `econ_book` | revision, current tick, next ids |
| `econ_resource` | resource definitions |
| `econ_account` | owner kind, frozen state, limits |
| `econ_storage` | account, capacity limits, world deposit settings |
| `econ_balance` | storage, resource, amount |
| `econ_transaction` | id, type, tick, request key (unique in the book), hash |
| `econ_posting` | transaction, storage, resource, amount |
| `econ_price` | merchant, item, buy, sell, bounds, stock |
| `econ_rule` | taxes, discounts, fees, sources, conversions, restrictions, availability |
| `econ_schedule` | recurring events and wages, next tick, state |
| `econ_loan` | terms, outstanding debt, state |

### Changes the save system needs

| Today | Problem | Change |
|---|---|---|
| Records flush when 50 are waiting | one transaction could be half written | a **record group** is written in one SQLite transaction; a hire puts the charge and the roster row in one group |
| Records over 20,000 are dropped when the store keeps failing | dropped economy rows would break the sums | after a drop, the whole book is rewritten at the next good flush (every economy write is an upsert) |
| Reads return all rows at once; a file is at most 64 MiB | history grows | S9 measures size and load time at 100,000 transactions |
| Continue goes back to the last node boundary | a replayed node could pay a reward twice | request keys made from run data (`node:choice`) are stored, so the second payment does nothing |

New tables need no migration line in `saves.lua`; S8 proves it with a version 2 save.

The economy is **not** changed during a battle in this plan, because turn rewind (feature 26) would not undo it.
Rewards are paid after the battle, as `funds` is today.

### Lua bindings

`bf.economy.*`: balance, earn, spend, transfer, purchase, refund, history, freeze, adjust, schedule, loan, convert,
advance. A refused operation returns `nil, message`, like `bf.save`. Calls that change data are refused in read-only
callbacks. Amounts must be Lua integers.

### Tests

| Id | Test | Checks |
|---|---|---|
| S1 | New campaign writes the book | every table matches `economy.lua` |
| S2 | Continue reads the book | same balances, history, prices, schedules, loans (T77) |
| S3 | One transaction is atomic on disk | a store failing on the second row leaves no part of it |
| S4 | A group is not split | the buffer fills in the middle of a group |
| S5 | Recovery after dropped records | the file matches memory after the store works again |
| S6 | Damaged data | changed balance, deleted posting, cut file: a message, no crash, nothing applied (T78) |
| S7 | Repeated Continue | 100 cycles; one book, no duplicated rows (T80) |
| S8 | Old save | a version 2 file opens, keeps its data and gets the new tables |
| S9 | Size and load time | 100,000 transactions fit under the limit |
| S10 | Saves off | the economy works in memory, no error |
| L1 | Config is validated | each kind of mistake names the entry |
| L2 | Config seeds the book | |
| L3 | Revision and new ids | the rules of the table above |
| L4 | Every binding | success and refusal |
| L5 | Read-only callbacks | changing calls are refused |
| L6 | Wrong types | fractions and strings are errors |
| M1 | Old `funds` becomes the opening balance | once, also after two Continues |
| M2 | A won map and a gift pay once | also after a replayed node |
| M3 | Hiring | charge and roster row together |
| M4 | A campaign with no economy file | behaves as before |

Both manuals are updated in E9 and E10. Existing tests that read `funds` (`funds_test`, `barracks_test`,
`gifts_test` and save tests) would change in E10. Each change is asked for first.

## Risks

* The ledger grows with every transaction, so save size and load time grow with it. T79 and S9 measure it. Archiving
  old records is not in this plan.
* One mutex limits parallel throughput. This is fine for a turn-based game.
* Act One has nothing to spend money on until the barracks. More economy does not change that without content.
* The 130 tests are much more than the current game uses. E1-E3 and E7-E10 are enough to replace `funds`; E4 to E6 can
  wait until a screen needs them. On that short path, E7 to E10 grow again when E4 to E6 add their records.
* Storages are part of every balance, so E1b comes before `Post` even though `funds` needs only one storage.
* The reference `value` limits what a designer can set: a conversion can never be a bargain. Lift this only with another
  protection against loops.

## Open questions

| # | Question | Recommended |
|---|---|---|
| 1 | Are ticks enough for timestamps, or are real dates needed too? What is one tick in the game: a campaign node? | ticks only; one node |
| 2 | Tax on the price before or after discounts? | after |
| 3 | Build order: all of E1 to E7 first, or the short path E1-E3 (with E1b), E7-E10 to replace `funds`, then E4-E6? | the short path |

Decided: the economy is its own library, `Economy.dll`.
