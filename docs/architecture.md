# Architecture

## Layering

plantuml file `architecture.puml` (first diagram: layering; second diagram: the extension points, embedded below and described in [extension-points.md](extension-points.md)).

Dependencies only point downwards: `FGrid` knows nothing about battles, `FBaseUnit` knows nothing about
the controller, and the controller is the only place where the pieces are combined.

The grid is its own library, `Grid.dll` (`Grid/` folder). `Battlefield.dll` links it publicly, because
`FBaseUnit` derives from `FGridEntity` and the controller and queries expose `FGrid`. `Grid.dll` depends on nothing.
Classes marked **(Grid.dll)** below live there; their include paths did not change.

`Movement.dll` (`Movement/` folder) is a third library for walking outside battle: it links `Grid.dll` only, never
Battlefield. `FMovementSystem` moves actors cell by cell on a caller-owned `FGrid`, with facing, input, locks, scripts,
interaction, pushing and save/load; the grid stays the only owner of walkability and occupancy. See
[features/39-movement-system.md](features/39-movement-system.md).

## Classes

| Class | File | Responsibility |
|---|---|---|
| `FGrid` **(Grid.dll)** | `Core/Grid.h` | Tile storage, bounds checks, tile weights, opaque tile tags (`SetTileTag`/`GetTileTag`/`SetTile`, never read by pathing/blocking/LOS), occupancy, unit positions, BFS path (`GetPath`), weighted search (`GetWeightedPath`, `GetWeightedDistance`, `GetWeightedNeighbours`), Manhattan neighbourhoods, line of sight, visible tiles, sight-blocking tiles and line of fire (`SetTileBlocksSight`, `HasLineOfFire`, `SetLineOfFireEnabled`, see `features/13-line-of-fire.md`). Search scratch buffers are generation-stamped so a search never clears arrays. State history reads and restores unit positions through the public `TryGetRecordedPosition` / `RestoreUnitPosition` (no friend class). `RestoreUnitPosition` releases the tile of an earlier record and refuses (returns false) a tile that holds another unit; `RemoveUnitFromTile` keeps the record, which is how a withdrawn unit has a position and no tile. |
| `FGridEntity` **(Grid.dll)** | `Core/GridEntity.h` | Anything that can stand on a tile: unit id, team, virtual `CanMove`. Identity-based equality. `ETeams` (`Enums/Teams.h`) lives in Grid.dll too. |
| `FBaseUnit` / `FUnit` | `Core/BaseUnit.h` | Health, AP/move budgets, weapon list (`AddWeapon`/`EquipWeapon`/`GetEquippedWeapon`, `FWeaponDef` in `Core/Weapon.h`), status-effect slots, turn state (`Wait`/`HasWaited`/`CanAct`), attribute bag (`SetAttribute`/`GetAttribute`), tag, display name, damage/heal, client-created status effects (`AddStatusEffect(std::unique_ptr<FBaseStatusEffect>)`), per-unit callbacks (`OnDeath`, `OnReceiveDamage`, `OnStatus*`). `FUnit` is the concrete unit with a convenient constructor. |
| `FBaseStatusEffect` / `FStatusEffect` | `Core/StatusEffects/` | A status identified by a `uint8` type id with a tick counter. The generic `FStatusEffect` drains the unit's AP and movement on every tick (a "stun"). Derive from `FBaseStatusEffect` for custom behaviour. |
| `FTeamSystem` | `Core/TeamSystem.h` | Current team, rotation, per-turn resource refresh (also clears the wait flag), "can this unit act now" (optionally rejecting units that waited, `SetRequireWait`), defeat/winner detection, unit id generation. |
| `FTroupe` | `Core/Troupe.h` | Owns the units of one team (`unique_ptr`), creates them (`CreateActor<T>`) and registers them in the team system. |
| `FBattlefieldData` | `Core/BattlefieldData.h` | The three troupes (Player, Enemy, Neutral). |
| `FWeaponDef` | `Core/Weapon.h` | Data-driven weapon: inclusive range band, damage, AP cost, opaque `typeTag` and `properties`. A unit owns a list and equips one. |
| `FAttackResult` | `Events/AttackResult.h` | `{damage, hit, critical, userValue}` returned by the client's `FBattleController::OnResolveAttack` hook; also what `PreviewAttack` returns. |
| `FActionDef` | `Core/Action.h` | Client-defined action: id, name, `apCost`, `endsUnitTurn` and optional `canUse` / `getTargets` / `execute` callbacks. Registered with `FBattleController::RegisterAction`, listed by `FBattleQueries::GetAvailableActions`, run by `PerformAction`. |
| `FTextSequence` / `FTextPage` | `Core/TextSequence.h` | Text mode: an ordered list of pages (`textId` + opaque `params`) the player advances (`Start`, `Advance`, `Skip`, `Reset`). States `NotStarted`/`Showing`/`Finished`. Standalone: knows nothing about the battle, never stores or renders text. |
| `FConversation` / `FConversationLine` / `FConversationChoice` | `Core/Conversation.h` | Conversation mode: a dialogue graph of lines (`speakerId`, `textId`, optional `next`, optional choices, opaque `params`). The client drives it with `Advance`/`Choose`/`Skip`; chosen choices record attributes in `GetResult()`. States `NotStarted`/`Showing`/`Finished`. Standalone, never stores or renders text. |
| `FCampaign` / `FCampaignNode` | `Core/Campaign.h` | Campaign: an ordered list of nodes (`id`, `kind` Text/Conversation/Skirmish/Custom, client `resource` id, opaque `params`, optional `onVictory`/`onDefeat` routes). The client reports each node's outcome with `CompleteNode`; the DLL applies the next-node rule, tracks completed ids and an attribute bag, and exposes `Save`/`Restore` plain data. States `NotStarted`/`InNode`/`Finished`/`Failed`. Standalone: owns no grid and no battle, never looks inside a node. |
| `FBattleHistory` / `FBattleStateRecord` | `Core/BattleHistory.h` | State history for rewind: `Capture` packs the controller's state into a compact record (a few hundred bytes for 20 units) plus a 64-bit hash; `Restore`/`RewindTo` put it back. Data that rarely changes (unit profiles, attribute maps, weapon lists, tile layer, client blobs) lives once in a de-duplicated, reference-counted pool. Owns no battle. See [features/12-battle-state-history.md](features/12-battle-state-history.md). |
| `FBattleStateCodec` | `Private/Core/BattleStateCodec.h` (internal) | Canonical varint encoding of a battle state, its FNV-1a 64 hash, and validate-then-apply restore. Friend of the controller, units, status effects, team system and troupes, so the public classes have no extra setters. It reaches the grid (which lives in Grid.dll) only through its public API. |
| `FBattleQueries` | `Core/BattleQueries.h` | Read-only questions about the battle (incl. `GetAttackArea` and `GetAttackableTargetsFrom` for weapon range bands, cut by line of fire when the grid has it on). Obtained from `FBattleController::GetQueryController()`. |
| `FBattleController` | `Core/BattleController.h` | Mutating operations + all battle-level events. Owns the troupes and team system, borrows the grid. `GetStateHash()` gives the 64-bit identity of the current battle state. Client callbacks run inside a depth counter, so a state restore is refused while one runs. |
| `FGridMath` **(Grid.dll)** | `Math/GridMath.h` | Grid ↔ world coordinate conversion (plain, centred, with offset). |
| `FGridLog` **(Grid.dll)** | `Platform/GridLog.h` | Log sink of the grid (`GRID_LOG`), silent unless a sink is installed. Also defines `ELogVerbosity` and `FLogSink`. |
| `FBattlefieldLog` | `Platform/BattlefieldLog.h` | Optional log sink replacing `UE_LOG`. It keeps no sink of its own: `SetSink`, `GetSink` and `Write` use `FGridLog`, so one sink receives the messages of both DLLs. |

## Ownership and lifetime

* The **grid is owned by the caller**; `FBattleController` stores a raw pointer. The grid must outlive the
  controller, and the controller must not be copied or moved after construction — its queries point at its own
  members. Create it in place (`FBattleController controller(&grid);`). Returning a prvalue from a factory is fine
  because of guaranteed copy elision.
* **Units are owned by their troupe** and live until `FBattlefieldData::Clear()` / `FTroupe::DestroyActor`.
  Dead units stay allocated (so event handlers can still read them) but are removed from their grid tile.
* Pointers returned by `SpawnUnit` stay valid for the controller's lifetime (units are heap allocated).

## Events

All events are `std::function` members that may be left empty.

| Source | Callback | Payload |
|---|---|---|
| Controller | `OnBattleStarted`, `OnBattleEnded`, `OnWinnerDeclared` | start data / winning team |
| Controller | `OnTurnStarted`, `OnTurnEnded` | team |
| Controller | `OnUnitSpawned` | unit, tile |
| Controller | `OnUnitMoved` | `FBattleMoveEvent{Unit, From, To}` |
| Controller | `OnUnitDidAttacked` | `FBattleAttackEvent{Attacker, Target, Damage, Hit, Critical, UserValue}` (the last three come from `FAttackResult`; `Hit=false` is a miss) |
| Controller | `OnUnitDidHealed` | `FBattleHealEvent{Attacker, Target, Value}` (`BattleHealEvent` kept as a deprecated alias for one release) |
| Controller | `OnUnitDamaged` / `OnUnitHealed` | `FBattleDamageEvent` / `FBattleHealedEvent` |
| Controller | `OnUnitDied`, `OnUnitActionPerformed`, `OnUnitWaited`, `OnUnitWithdrawn` (feature 14) | unit |
| Controller | `OnActionPerformed` | unit, action id (fired by `PerformAction`, after `OnUnitActionPerformed`) |
| Controller | `OnStatusAdded/Removed/Triggered` | unit, status type |
| Controller | `OnStateRestored` | turn, team (fired once after `FBattleHistory::Restore`; no per-unit event fires during a restore) |
| Controller | `OnRestoreStatusEffect` (factory hook) | unit, status type, ticks → a new client status effect (only for client types the unit no longer has) |
| Text sequence | `OnPageShown`, `OnFinished` | page + index / none (fire after the state update; `Advance`/`Skip` called inside are queued) |
| Conversation | `OnLineShown`, `OnChoiceMade`, `OnFinished` | line / line + choice index / none (fire after the state update; `Advance`/`Choose`/`Skip` called inside are queued) |
| Campaign | `OnNodeEntered`, `OnNodeCompleted`, `OnCampaignFinished`, `OnCampaignFailed` | node / node + outcome / none / defeated node (fire after the state update; `CompleteNode`/`GotoNode` called inside are queued) |
| Unit | `OnDeath`, `OnReceiveDamage`, `OnReceivedHeal`, `OnStatusAdded/Removed/Triggered` | raw unit-level hooks (the controller installs its own on spawn) |

## DLL boundary

* `BATTLEFIELD_API` (in `Platform/CoreTypes.h`) expands to `__declspec(dllexport)` while compiling the library
  (`BATTLEFIELD_EXPORTS`), `__declspec(dllimport)` for clients, and `visibility("default")` elsewhere.
  Define `BATTLEFIELD_STATIC` to compile the sources straight into an application instead.
* `GRID_API` (in `Grid/Public/Platform/GridTypes.h`, which `CoreTypes.h` includes) works the same way for Grid.dll:
  `GRID_EXPORTS` while building it, `GRID_STATIC` to compile it in. `BATTLEFIELD_STATIC` does not imply it: Grid is a
  shared target in CMake, so a client that wants everything static compiles `Grid/Private` too and defines both. The
  fixed-width aliases (`int32`, `uint8`…) and the C4251 pragma are defined once, in `GridTypes.h`.
* A client needs both DLLs next to its executable (`Battlefield.dll` and `Grid.dll`).
* `Dialog.dll` (`Dialog/` folder, [dialog.md](dialog.md)) is separate: it depends on neither, and a client that runs
  conversations copies it too.
* The API is a C++ API (classes with STL members), so client and DLL must be built with the same compiler and
  the same (dynamic) C runtime. Warning C4251 is silenced for that reason.
* The tests DLL, by contrast, exposes a flat **C** API (see [testing.md](testing.md)) that any language can call.

## Extension points

The client owns all game design; the DLL only stores data (`FWeaponDef`, attributes, tile tags) and calls back
(`OnResolveAttack`, `FActionDef` callbacks). See [extension-points.md](extension-points.md) for examples and the rule
that hooks must not mutate the battle.

```plantuml
@startuml
title Extension points (client-owned data and callbacks)
skinparam shadowing false
hide empty members

class FBattleController {
  +OnResolveAttack : function<FAttackResult(FBaseUnit&, FBaseUnit&, const FWeaponDef&)>
  +OnActionPerformed : function<void(const FBaseUnit*, const FName&)>
  +RegisterAction(FActionDef)
  +UnregisterAction(id)
  +PerformAction(unit, id, target)
  +PreviewAttack(attacker, target) : FAttackResult
  +AttackUnitWithWeapon(attacker, target)
  +WaitUnit(unit)
  +WithdrawUnit(unit)
}
class FBattleQueries {
  +GetAttackArea(unit, tile, out)
  +GetAttackableTargetsFrom(unit, tile, out)
  +GetAvailableActions(unit, out)
}
class FBaseUnit {
  +AddWeapon / RemoveWeapon / EquipWeapon
  +GetEquippedWeapon() : const FWeaponDef*
  +SetAttribute / GetAttribute
  +Wait() / HasWaited() / CanAct()
  +AddStatusEffect(unique_ptr<FBaseStatusEffect>)
}
class FWeaponDef <<struct>> {
  id, name
  minRange, maxRange
  baseDamage, apCost
  typeTag (opaque)
  properties (opaque)
}
class FActionDef <<struct>> {
  id, name, apCost, endsUnitTurn
  canUse(const FBaseUnit&) : bool
  getTargets(const FBaseUnit&, out)
  execute(FBaseUnit&, target) : bool
}
class FAttackResult <<struct>> {
  damage, hit, critical
  userValue (opaque)
}
class FBattleAttackEvent <<event>> {
  Attacker, Target, Damage
  Hit, Critical, UserValue
}
class FBaseStatusEffect <<client may derive>>

FBattleController *-- "0..*" FActionDef : registry
FBattleController --> FBattleQueries : GetQueryController()
FBattleController ..> FAttackResult : hook returns
FBattleController ..> FBattleAttackEvent : raises
FBattleQueries ..> FActionDef : filters by canUse + AP
FBaseUnit *-- "0..*" FWeaponDef : weapons, one equipped
FBaseUnit *-- "0..8" FBaseStatusEffect
FAttackResult ..> FBattleAttackEvent : copied into
note bottom of FBattleController
  Hooks must not mutate the battle
  (except FActionDef::execute).
end note
@enduml
```

### Callback ownership and lifetime

* Every `std::function` (events, `OnResolveAttack`, `FActionDef` callbacks) is **copied into** the controller, so
  the client may let its own handle go. Captured references and pointers are the client's to keep alive.
* `FActionDef` is copied on `RegisterAction`; `PerformAction` runs a copy, so `execute` may register or unregister
  actions. Pointers from `GetAvailableActions` and `GetEquippedWeapon` are invalidated by registry / weapon-list changes.
* `AddStatusEffect(std::unique_ptr<FBaseStatusEffect>)` moves ownership to the unit.
* `OnResolveAttack` runs while the controller is in the middle of an attack: it must only read (asserted in debug).
