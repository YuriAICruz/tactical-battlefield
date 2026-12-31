# 37: plan to run the battle on `FBattlefield` (Q9)

A plan only. No code has changed.

## Today

`FBattleController` and `FBattleQueries` hold an `FGrid*`. They use it for unit positions, moves, path and reach
queries, line of sight and line of fire. `BattleStateCodec` saves and restores through the same grid.
`FBattlefield` knows about none of this and holds no combat rules.

## Goal

The controller asks `FBattlefield` where units are and what they can reach and see. Games that build the controller
on an `FGrid` keep working, with the same results and the same saves.

```plantuml
@startuml
class FBattleController
interface IBattleSpace {
  position of a unit
  move / remove a unit
  path, reach and cost
  line of sight / fire
}
class FGridSpace
class FFieldSpace
FBattleController --> IBattleSpace
IBattleSpace <|.. FGridSpace
IBattleSpace <|.. FFieldSpace
FGridSpace --> FGrid
FFieldSpace --> FBattlefield
@enduml
```

## Steps

Each step builds, passes all tests and can be merged alone.

| # | Step | Done when |
|---|---|---|
| 1 | Add `IBattleSpace` and `FGridSpace`; the controller and queries use only the interface. | Every existing test passes unchanged. |
| 2 | Add `FFieldSpace`, keyed by unit id (`FUnitRecord` mirrors `FBaseUnit`). | The controller tests also pass on a flat, one-layer `FBattlefield`. |
| 3 | Give the public API spots (`layer, x, y`) next to the current coordinates, which mean layer 0. | Old calls compile and behave the same. |
| 4 | Save and restore: the state record stores the layer and, for a field, the battlefield bytes. | Old saves load; new ones round-trip. |
| 5 | Lua bindings and the game manual (`BattlefieldGame` repo, separate task). | The game can start a battle on a field. |

## Decisions needed before step 2

| Question | Recommendation |
|---|---|
| Does `FGrid` stay supported for good? | Yes: flat games need nothing more. |
| Who owns movement cost: `FMoveRules` or the unit's stats? | The unit's movement points pay; `FMoveRules` prices the ground. |
| Area attacks and vision ranges across layers? | Same layer only until [sight between floors](37-sight-between-floors-plan.md) exists. |

## Risks

* Both spaces must agree on a flat map. The two pathfinders differ today (diagonals, ally pass-through, zone
  rules), so step 2 starts with a test that compares them on the same maps.
* `GetStateHash` must not change for `FGrid` games, or recorded histories stop matching.
