# 15 Corner fire: lean out of cover to shoot

Status: **implemented**. Depends on 13 (line of fire). Asked for by the game: a unit in cover at a corner attacks as if
it stepped one tile out, as in a cover shooter.

## API

| Call | Meaning |
|---|---|
| `FGrid::GetFiringTiles(from, tiles)` | `from`, then the lean-out tiles (only with line of fire on). |
| `FGrid::FindShot(from, to, minRange, maxRange, fire)` | The tile a weapon fires `to` from; leans only when `maxRange > 1`. |
| `FBattleQueries::FindShot` / `FindReturnShot` | The same for a unit's equipped weapon, and the shot back. |

`GetAttackArea`, `GetAttackableTargets*` and `AttackUnitWithWeapon` include the lean. The unit never moves.

## The rule

```plantuml
@startuml
title Is a sideways tile a lean-out tile?
start
if (An orthogonal neighbour of the unit blocks sight?) then (no)
  :only the own tile;
  stop
endif
:step = one tile perpendicular to that blocker;
if (step walkable, not blocking sight,\nand the tile beside the blocker open?) then (yes)
  :the unit can lean out to step;
else (no)
  :not on this side;
endif
stop
@enduml
```

* Range and line of fire count from the lean tile. Units on it are ignored: leaning is not a move.
* The shot back reaches a foe on its own tile or, when it had to lean to shoot, on the tile it leaned out to. Only the
  tile it really shot from counts: if the shooter cannot reach that tile (range or minimum range), there is no shot
  back, even when the foe's other lean tile would be in reach.
  A unit that is not shooting is never exposed.
