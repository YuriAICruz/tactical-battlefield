# Economy.dll

`Economy/` is its own library: pure C++20, no dependency on `Battlefield` or `Grid`. A client links `Economy::Economy`
(`find_package(Economy CONFIG)`). The public headers are in `Economy/Public/Economy/`.

```plantuml
@startuml
rectangle "client" as C
rectangle "FEconomy\n(Economy.h)" as E
rectangle "records\n(Records.h)" as R
rectangle "EconomyRows\n(Rows.h)" as W
database "client's store" as S
C --> E : grant, buy, advance...
E --> R : Export / Import
R --> W : Write / Read
W --> S : (kind, key, data) rows
@enduml
```

## Model

| Thing | What it is |
|---|---|
| resource | a definition with an id: money, wood, reputation... all work the same way; amounts are whole numbers |
| account | who owns: player, NPC, merchant, establishment, world. System accounts (`@mint`, `@sink`, `@admin`, `@exchange`) are the other side of creation and destruction |
| storage | where inside an account; every account has one with its own id; capacity by resource, category, weight, volume |
| transaction | one record of the append-only ledger: postings that sum to zero per resource, with a hash chain |

## Rules

* Every change is atomic: all of it happens or none of it.
* A request key makes a change happen once; the same key for another request is `DuplicateRequest`. A repeat gets the
  first result even if a rule added since would refuse it.
* A partial exchange pays as much of each cost as it can while leaving room for the fee, cuts every reward to the paid
  share of the least paid cost (rounded down), and reports the rest.
* A discount never takes a price below what the merchant pays back for the same goods, or below the line's `min`.
* `ReplaceSchedule` changes a running schedule's terms and keeps its next tick, pause, order and debts.
* A refusal is an `EEconomyError`, never an exception.
* Beside grants and transfers: sources with a limit, freezing, limits per transaction and per period, fees, admin
  adjustment, conversion at a fair rate, merchants with stepped demand pricing, discounts, taxes, refunds, scheduled
  payments, restrictions by region, faction and establishment, and loans.
* `Import` checks that the records agree with each other (balances match the ledger, hashes chain) and refuses the
  whole state otherwise.

## Storing it

`EconomyRows::Write(state, afterId)` gives the state as text rows; ledger rows up to `afterId` are left out, so a client
appends those and rewrites the rest, emptying rows that disappeared. `EconomyRows::Read(rows)` takes them in any order.
The game keeps them in the table `econ_record` of its save.

## Limits

* Time is in ticks the client advances; there is no wall clock.
* At most 1,000 catch-up runs of a schedule per advance.
* `Export()` copies the whole ledger. A store that already has the older records passes the last id it wrote,
  `Export(afterId)`, and gets only the newer ones; such a part cannot be imported.

The design and the decisions taken are in [features/38-economy-system.md](features/38-economy-system.md) and
[features/38-economy-decisions.md](features/38-economy-decisions.md).
