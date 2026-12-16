# 36 Reaction attack: a shot outside the unit's turn

Status: **implemented**. Depends on 06 (attack resolve hook), 13 (line of fire) and 15 (corner fire). Asked for by the
game (`BattlefieldGame`, gameplay rework): an **overwatch** action. A unit that watches the field shoots at the first
enemy that moves into its reach, during the **other** team's turn.

`AttackUnitWithWeapon` cannot do that: it needs the attacker's team to be the acting team and it spends action points.
The DLL adds one call that keeps every other rule of an attack, and leaves the design (who may watch, when the shot
comes, how accurate it is, whether the target answers) to the client.

## API

| Call | Meaning |
|---|---|
| `FBattleController::ReactionAttack(shooter, target)` | `shooter` attacks `target` with its equipped weapon: hostile units only, the weapon's range band, line of fire and leaning out (`FindShot`), the `OnResolveAttack` hook, damage, and the same events (`OnUnitDidAttacked`, `OnUnitDamaged`, `OnUnitDied`). **No** acting-team check and **no** action points. |

`false` for a null, dead or same unit, for a friend, for an unarmed shooter and for a target out of reach or out of
line of fire. There is **no counter-attack**: a client that wants one calls the counter itself.

It may be called from an event handler: `OnUnitMoved` fires after the mover has arrived, so a client can fire at the
unit that just moved (that is how overwatch works). It may not be called from `OnResolveAttack`.

```plantuml
@startuml
title Overwatch (client side) on top of ReactionAttack
participant "enemy unit" as E
participant "FBattleController" as B
participant "client (Lua)" as C
C -> C : the watching unit ends its turn\nattribute overwatch = 1
E -> B : MoveUnit(destination)
B -> C : OnUnitMoved(unit, x, y)
C -> C : which watchers can reach (x, y)?
C -> B : ReactionAttack(watcher, unit)
B --> C : events (attacked, damaged, died)
C -> C : the watcher's overwatch ends
B --> E : MoveUnit returns
@enduml
```

## Tests

| Test | Covers |
|---|---|
| `Controller.ReactionAttackShootsOffTurnAndCostsNothingTest` | a normal attack is refused off turn, the reaction shot is not; no action points; one event |
| `Controller.ReactionAttackKeepsRangeTeamAndLineOfFireRulesTest` | null, self, friend, out of reach, blocked line of fire, unarmed |
| `Controller.ReactionAttackUsesTheResolveHookAndWorksInsideAMoveEventTest` | the hook decides the result; callable from `OnUnitMoved` |
