# 12 Battle state history: compact per-turn state records for rewind

Status: **implemented** (DLL side). Only the game-side task below is open. Depends on nothing new (uses `FBattleController`, `FGrid`, `FBaseUnit`, `FTeamSystem` as they are).

The client wants a list of battle states, one per turn (or per action), so the player can **rewind** to an earlier point. Each entry must be small: a full copy of every unit (names, weapon lists, attribute maps as strings) every turn wastes memory, and almost none of it changes between turns.

A hash alone is not enough: it identifies a state but cannot rebuild it. So each entry is a **compact state record** (packed bytes that can be restored) plus a **64-bit hash** of those bytes (cheap identity for comparing states, finding duplicates and checking desyncs). The parts that rarely change (unit profiles, weapon lists, attributes, tile layer) are stored once in a shared, de-duplicated pool and records point at them by index.

The DLL still knows no game design: it packs only data it already stores. Anything the client keeps outside the DLL (Lua state, its RNG seed, objective flags) goes into an opaque client blob attached to the record.

## Concepts

| Concept | Owner | Meaning |
|---------|-------|---------|
| `FBattleStateRecord` | DLL | One saved state: `hash` (FNV-1a 64 of `bytes`), `turn`, `team` (readable without decoding), `bytes` (packed dynamic state with pool references). |
| State pool | DLL (inside `FBattleHistory`) | De-duplicated blobs keyed by content hash: unit profiles, attribute maps, weapon lists, tile layers, client blobs. A blob shared by 100 records is stored once. |
| `FBattleHistory` | DLL | Ordered list of records + the pool. `Capture`, `Restore`, `RewindTo`, `Truncate`, optional record cap. Owns no battle. |
| `FBattleController::GetStateHash()` | DLL | Hash of the current state, same value `Capture` would store. Lets tests and clients compare states without keeping a record. |
| Client blob | client | Opaque `std::vector<uint8>` saved with a record and handed back on restore (Lua RNG state, scripted flags...). Never read by the DLL. |
| `OnRestoreStatusEffect` | client | Factory hook: rebuilds a client-defined status effect (`type`, `ticks`) on restore. Built-in `FStatusEffect` types are rebuilt by the DLL. |

## What goes into a record

Split by how often it changes. Dynamic data lives in the record; slow data lives in the pool and the record keeps a `uint16` index to it.

| Data | Where | Encoding |
|------|-------|----------|
| Turn number, current team, `requireWait`, next unit id | record header | varints |
| Per unit: id, flags (alive, waited, on grid, withdrawn since feature 14), position, health, AP, move, equipped weapon index | record, one entry per unit | varints (zig-zag for signed) |
| Per unit: active status effects (`type`, `ticks`) | record, after the unit entry | count + pairs of varints |
| Per unit profile: team, name, tag, base combat stats, base turn resources | pool, referenced by index | canonical bytes |
| Per unit attributes (`std::map<FName, int32>`) | pool | sorted key/value pairs |
| Per unit weapon list (`std::vector<FWeaponDef>`) | pool | canonical bytes |
| Grid tile layer (weights, tags and the blocks-sight flag of feature 13) | pool, one reference per record | canonical bytes; usually the same blob for the whole battle |
| Client blob | pool | as given |

Not in a record: callbacks, the action registry and `OnResolveAttack` (client code, not state), grid search scratch buffers, occupancy (rebuilt from unit positions), the team system's actor list (rebuilt from units).

Rules for the encoding:
- **Canonical**: units sorted by id, maps sorted by key, no padding. The same state always gives the same bytes, so the same hash.
- **Varints**: small numbers (HP 17, AP 3, x 12) take one byte; full `int32` range still works.
- **Hash**: FNV-1a 64 over the record bytes, with the referenced pool blobs folded in by their own hash, so two records with the same hash describe the same full state. The client blob is not hashed, so the hash is the battle's alone and equals `FBattleController::GetStateHash()`. No new dependency.

Rough size, 20 units, one status effect on average: header ~6 bytes, ~12 bytes per unit, so **about 250 bytes per record** plus 8 for the hash. 200 turn phases ≈ 50 KB. The pool adds one copy of each distinct profile, attribute map and weapon list. Attributes that change every turn (XP) cost one new attribute blob per change, still far less than a full copy.

## API sketch (`Public/Core/BattleHistory.h`)

```cpp
struct BATTLEFIELD_API FBattleStateRecord
{
    uint64 hash = 0;              // identity of the full state (record + referenced blobs)
    int32 turn = 0;               // copied from the header, for listing without decoding
    ETeams team = ETeams::Player;
    std::vector<uint8> bytes;     // packed dynamic state, pool references inside
};

class BATTLEFIELD_API FBattleHistory
{
public:
    explicit FBattleHistory(int32 maxRecords = 0);   // 0 = unlimited; over the cap the oldest record is dropped

    // Packs the controller's current state. Returns the new record index, -1 when the controller has no grid.
    // Allowed inside callbacks (it only reads).
    int32 Capture(const FBattleController& controller, const std::vector<uint8>& clientData = {});

    // Puts the controller back in record `index`. Validates the whole record before changing anything:
    // false (and no change) on a bad index, a grid size mismatch, or a client status type with no factory.
    bool Restore(FBattleController& controller, int32 index, std::vector<uint8>* outClientData = nullptr) const;

    // Restore + drop every record after `index` (the usual "rewind" for the player).
    bool RewindTo(FBattleController& controller, int32 index, std::vector<uint8>* outClientData = nullptr);

    void Truncate(int32 count);                      // keep the first `count` records, release unused pool blobs
    void Clear();

    int32 GetCount() const;
    const FBattleStateRecord& GetRecord(int32 index) const;
    int32 FindByHash(uint64 hash) const;             // last record with that hash, -1 if none
    size_t GetMemoryUsage() const;                   // records + pool, in bytes
    int32 GetPoolBlobCount() const;                  // distinct blobs in the pool
};

// Added to FBattleController
uint64 GetStateHash() const;
std::function<std::unique_ptr<FBaseStatusEffect>(FBaseUnit& unit, uint8 type, uint32 ticks)> OnRestoreStatusEffect;
std::function<void(int32 turn, ETeams team)> OnStateRestored;
```

Packing and unpacking need private controller, unit and team-system data; they live in an internal `FBattleStateCodec` (`Private/Core/BattleStateCodec.h`) declared `friend` where needed, so the public classes get no new setters.

```plantuml
@startuml
title Battle state history
skinparam shadowing false
hide empty members

class FBattleHistory {
  +Capture(controller, clientData) : int32
  +Restore(controller, index, outClientData) : bool
  +RewindTo(controller, index, outClientData) : bool
  +Truncate(count)
  +FindByHash(hash) : int32
  +GetMemoryUsage() : size_t
}
class FBattleStateRecord <<struct>> {
  hash : uint64
  turn : int32
  team : ETeams
  bytes : vector<uint8>
}
class "State pool" as Pool {
  blobs keyed by content hash
  unit profiles, attributes,
  weapon lists, tile layers,
  client blobs
}
class FBattleStateCodec <<internal>> {
  +Encode(controller, pool) : record
  +Decode(record, pool) : decoded state
  +Apply(decoded, controller) : bool
}
class FBattleController {
  +GetStateHash() : uint64
  +OnRestoreStatusEffect
  +OnStateRestored
}

FBattleHistory "1" *-- "0..*" FBattleStateRecord
FBattleHistory "1" *-- "1" Pool
FBattleStateRecord ..> Pool : uint16 references
FBattleHistory ..> FBattleStateCodec
FBattleStateCodec ..> FBattleController : friend access
@enduml
```

## Restore rules

- **Validate, then apply.** The record is decoded into a temporary state and checked first (grid size, every status type rebuildable, pool references valid). Only then is the controller changed, so a failed restore changes nothing.
- **Units kept in place.** A unit present now and in the record is updated in place, so the client's `FBaseUnit*` stays valid.
- **Units spawned after the record** are destroyed (removed from grid, troupe and team system). Pointers to them become invalid; `OnStateRestored` is the client's signal to re-read its unit list.
- **Units destroyed after the record** (`FTroupe::DestroyActor`) are recreated from their pool profile **with the same id**. Dead units are not destroyed by the battle, so this happens when a new `StartBattle` cleared the old units (or a client destroyed units itself).
- **Status effects** are rebuilt with their `ticks`: built-in types by the DLL, client types through `OnRestoreStatusEffect` (required for any type the DLL cannot build).
- **Events**: no per-unit events (`OnUnitMoved`, `OnUnitDamaged`, `OnStatusAdded`...) fire during a restore; `OnStateRestored(turn, team)` fires once after it.
- **Not from callbacks**: `Restore` returns `false` when called from inside any controller callback or hook (events, `OnResolveAttack`, action `canUse`/`execute`, `OnRestoreStatusEffect`). `Capture` only reads, so it is allowed anywhere, which is what makes capturing in `OnTurnStarted` work.
- **Turn and winner**: turn number, current team and `requireWait` are restored; winner state follows from the restored units.

## Runtime sequence (turn-by-turn history and rewind)

```plantuml
@startuml
title Capture each turn, rewind on request
actor Player
participant "Client (Lua + UI)" as Client
participant FBattleHistory as Hist
participant FBattleController as Battle

Client -> Battle : StartBattle(data)
Battle -> Client : OnTurnStarted(Player)
Client -> Hist : Capture(controller, luaState)
note right : record 0
Client -> Battle : moves, attacks, EndTurn()
Battle -> Client : OnTurnStarted(Enemy)
Client -> Hist : Capture(controller, luaState)
note right : record 1
Client -> Battle : enemy AI acts, EndTurn()
Battle -> Client : OnTurnStarted(Player)
Client -> Hist : Capture(controller, luaState)
note right : record 2
Player -> Client : rewind to my previous turn
Client -> Hist : RewindTo(controller, 0, &luaState)
Hist -> Battle : validate, then apply record 0
Battle -> Client : OnStateRestored(turn 1, Player)
Client -> Client : reload Lua state, refresh UI
note right : records 1 and 2 dropped
@enduml
```

`Capture` is client-driven: the client decides the granularity (every turn phase in `OnTurnStarted`, or after every action for a per-move undo). The DLL consumes no randomness, so a rewound battle replays the same way if the client restores its RNG from the client blob.

## Out of scope (stays on the game side)

The rewind UI and its limits (how many rewinds, only on the player phase...), saving the history to disk (the client may serialise the records; `bytes` and pool blobs are plain data), the Lua state format inside the client blob, replays and networking. Saving a battle in the middle of a campaign skirmish is not required here, but this task makes it possible later.

## Tasks
- [x] `Private/Core/BattleStateCodec.h/.cpp`: canonical varint encoding of the header and unit entries, decode into a temporary state, apply; `friend` access in `FBattleController`, `FBaseUnit`, `FBaseStatusEffect` (ticks), `FTeamSystem`, `FTroupe` (spawn with a given id) and `FGrid` (tile layer).
- [x] State pool: blobs de-duplicated by content hash, reference counted so `Truncate` / record cap release unused blobs.
- [x] `Public/Core/BattleHistory.h` and `Private/Core/BattleHistory.cpp`: `FBattleStateRecord`, `FBattleHistory` as sketched, added to the `Battlefield` target.
- [x] FNV-1a 64 hashing of records with referenced blobs folded in; `FBattleController::GetStateHash()`.
- [x] Restore rules above: validate-then-apply, units kept in place / destroyed / recreated with the same id, status rebuild with `OnRestoreStatusEffect`, `OnStateRestored`, callback guard.
- [x] Tests in `BattlefieldTests/Private/Tests/BattleHistoryTests.cpp` (add the file to `BattlefieldTests/CMakeLists.txt`):
  - capture → change → restore gives the same `GetStateHash()` as at capture time, and every unit field (position, HP, AP, move, waited, equipped weapon, attributes, weapons, statuses with ticks) matches;
  - the same state captured twice gives the same hash and the same bytes (canonical encoding); any single field change gives a different hash;
  - `RewindTo` drops later records; `Truncate` and the record cap release pool blobs (`GetMemoryUsage` goes down);
  - pool de-duplication: 100 captures of a battle where only HP changes store one copy of each profile, weapon list and tile layer;
  - size budget: a 20-unit record stays under a fixed byte budget (guards against format bloat);
  - a unit spawned after the record is removed on restore; a unit destroyed after the record is recreated with the same id; pointers to kept units stay valid;
  - client status effect restored through `OnRestoreStatusEffect`; missing factory makes `Restore` return `false` and change nothing;
  - bad index, grid size mismatch, call from inside a callback: `-1` / `false`, nothing changed;
  - client blob round trip;
  - no per-unit events during restore, `OnStateRestored` fires once;
  - integration: play three turns, rewind to turn 1, replay the same moves, the hash matches the original turn 3 record.
- [x] Docs: `FBattleHistory` and the new events in `architecture.md`, a rewind section in `extension-points.md` (capture in `OnTurnStarted`, client blob, `OnRestoreStatusEffect`), the new suite and test count in `testing.md`, the test count in `README.md`, this file moved to `finished/` once the game side is done.
- [ ] Game side (separate task in `BattlefieldGame/docs/features`): capture in `OnTurnStarted`, Lua state and RNG into the client blob, rewind UI.

## Implementation notes
- Record layout (all varints, signed values zig-zag): `version turn team requireWait nextId tiles(ref) hasClient [client(ref)] unitCount`, then per unit `id profile(ref) attributes(ref) weapons(ref) flags [x y] health ap move equipped statusCount {slot<<1|builtin type ticks}`. Units are written per troupe (Player, Enemy, Neutral) in troupe order, so a restore puts back the same iteration order too. The layout is documented in `Private/Core/BattleStateCodec.h`.
- Refs are pool indexes (varints, so one byte for the first 128 blobs). The hash folds in each blob's content hash instead of the index, so it does not depend on the pool.
- Measured: a 20-unit record with 10 status effects is under 300 bytes (`RecordSizeBudgetTest`); 101 captures where only HP changes add no pool blob (`PoolDeduplicatesUnchangedDataTest`).
- The pool is reference counted per use; `Truncate`, `RewindTo` and the record cap walk the dropped record's refs and free blobs that reach zero. Freed slots are reused.
- A dead unit keeps its last grid position (the grid does that too) but is not on its tile; both facts are recorded (`hasPosition`, `onTile`) and restored.
- A unit whose id exists but whose team differs from the record is treated as missing: it is destroyed and recreated.
- Built-in effects are recognised by their dynamic type (`typeid == FStatusEffect`). A client effect still present on a kept unit is kept as the same object (no factory call); otherwise `OnRestoreStatusEffect` must return an effect built for that unit with that type, or the restore fails before anything changes. Factories run during the check phase.
- The controller now routes every client callback through `Notify`, which counts callback depth; `Restore` is refused while the depth is above zero. Per-unit hooks moved into `InstallUnitHooks`, which the restore also calls for recreated units.
- `FindByHash` compares hashes only (a 64-bit collision between two different states is not guarded against).
- Added `GetPoolBlobCount()` (not in the sketch) for clients and tests.
- 19 tests in the `Hellmarch.Battlefield.History.*` suite, including three turn-determinism tests: replaying the same record with the same actions (10 times, from a Player-phase and an Enemy-phase record, and in fresh controllers) always gives the same result hash and event sequence.

## Done when
A client can capture the battle every turn for a few hundred bytes per record, rewind to any of them with one call, get back exactly the state it captured (same hash), and the DLL still knows nothing about what units, weapons or statuses mean.

## Files
New `Public/Core/BattleHistory.h`, `Private/Core/BattleHistory.cpp`, `Private/Core/BattleStateCodec.h`, `Private/Core/BattleStateCodec.cpp`, `BattlefieldTests/Private/Tests/BattleHistoryTests.cpp`; `Public/Core/BattleController.h`, `BaseUnit.h`, `BaseStatusEffect.h`, `TeamSystem.h`, `Troupe.h`, `Grid.h` (friend declarations only), `Battlefield/CMakeLists.txt`, `BattlefieldTests/CMakeLists.txt`, `docs/architecture.md`, `docs/extension-points.md`, `docs/testing.md`, `docs/README.md`.
