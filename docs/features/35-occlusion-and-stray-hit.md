# 35 Occlusion: units in the line of fire, and the stray hit

Status: **implemented**. Depends on 13 (line of fire) and 06 (attack resolve hook). Asked for by the game
(`BattlefieldGame`, gameplay rework): a unit standing between a shooter and its target gives the target cover, and a
shot that misses may hit the unit in the way.

The DLL still knows no game design. It only answers two questions the client cannot answer exactly on its own:

1. *Which tiles does a shot pass through?* (so the client can look at what stands there)
2. *Hurt this unit as a side effect of another unit's attack.* (so the damage, events and deaths go through the same
   code as every other hit)

What counts as cover, how often a miss goes astray and how much it hurts are the client's rules (Lua, `rules/combat.lua`).

## API

| Call | Meaning |
|---|---|
| `FGrid::GetTilesOnLine(from, to, tiles)` | The tiles whose inside the straight segment from the centre of `from` to the centre of `to` enters, **nearest to `from` first**, without `from` and `to`. `tiles` is cleared first; it stays empty when a tile is outside the grid, for the same tile and for adjacent tiles. |
| `FBattleController::StrayHit(shooter, victim, damage)` | `victim` takes `damage` whatever its team and the distance. The shooter pays no action points and needs no turn. Fires `OnUnitDidAttacked` (shooter, victim, damage), `OnUnitDamaged` and `OnUnitDied` like any other hit. `false` for a null unit, for the shooter as its own victim and for a dead victim. Negative damage counts as 0. Not callable from `OnResolveAttack`. |

`GetTilesOnLine` uses the **same exact integer maths** as `HasLineOfFire` (doubled coordinates, fractions compared by
cross-multiplying, no floating point), so the two always agree: a segment that only touches a grid corner, or runs
along a tile edge, does **not** enter the tiles beside it. It does not look at sight flags, units, tile weights or the
line-of-fire switch: it lists tiles, and the client decides what matters on them.

```plantuml
@startuml
title One shot with occlusion (client side, rules/combat.lua)
participant "client (Lua)" as C
participant "FGrid" as G
participant "FBattleController" as B
C -> G : GetTilesOnLine(fire tile, target tile)
G --> C : tiles, nearest first
C -> C : units on those tiles = occluders\ncover = best(tile cover, half cover if any occluder)
C -> B : AttackUnitWithWeapon (OnResolveAttack rolls the hit)
B --> C : result (miss)
C -> C : stray roll succeeds: victim = nearest occluder
C -> B : StrayHit(shooter, victim, damage)
B --> C : events: attacked, damaged, died
@enduml
```

## Tests

| Test | Covers |
|---|---|
| `Grid.TilesOnLine.StraightLineNearestFirstAndSymmetricInSet` | order from both ends |
| `Grid.TilesOnLine.ExactDiagonalTouchesCornersWithoutEnteringTheSideTiles` | a 45 degree line lists only its own tiles |
| `Grid.TilesOnLine.ShallowLineEntersEachTileItCrosses` | a shallow line, in the order it enters tiles |
| `Grid.TilesOnLine.SameAdjacentAndOutOfBoundsGiveNothing` | empty results, list cleared first |
| `Grid.TilesOnLine.IgnoresSightFlagsUnitsAndTheLineOfFireSwitch` | what it does not look at |
| `Grid.TilesOnLine.EveryTileOnTheLineIsNotAKnownBlockerWhenTheShotIsFree` | agrees with `HasLineOfFire` on every pair of a 7x7 grid |
| `Controller.StrayHitDamagesAnyUnitWithoutCostTest` | friend and foe victims, no cost, events |
| `Controller.StrayHitRefusesBadCallsAndCanKillTest` | null and self calls, negative damage, a lethal hit, a dead victim |
