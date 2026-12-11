# 14 Withdraw: a unit leaves the battle alive

Status: **implemented**. Depends on 12 (battle state history). Asked for by the game's feature 29 (`BattlefieldGame/docs/features/29-enemy-waves.md`, enemy waves and the escape objective).

Before this feature the only way a unit left a battle was death. An escape mission needs a unit to **leave the map alive**: it is not a loss, it gives no death event, and a team whose last units escaped has not been wiped out. Whether escaping wins or loses the battle is the client's objective, not the DLL's.

## API

| Call | Meaning |
|---|---|
| `FBattleController::WithdrawUnit(unit)` | Takes a living unit off the battle: it leaves its tile, the live units (`GetUnitsForTeam`) and the actable units, keeps its health, and `OnUnitWithdrawn` fires. No death event and no winner check. The unit object is kept, so a state restore can put it back. Returns `false` (nothing changes) for a null, dead or already withdrawn unit. Any team, any phase. |
| `FBattleController::OnUnitWithdrawn` | Fired by `WithdrawUnit` after the tile is cleared. |
| `FBaseUnit::IsWithdrawn()` | `true` after `WithdrawUnit`. |
| `FBaseUnit::IsAlive()` | Now "health above 0 **and** not withdrawn": a withdrawn unit cannot move, act, wait, be healed or be targeted, because every one of those checks `IsAlive`. |

## Victory

A team is defeated when it has no unit that is alive **or withdrawn** (`FTeamSystem::IsTeamDefeated`). So:

| Player team | `HasWinner()` |
|---|---|
| some alive | as before |
| none alive, some withdrew (any number died) | `false`: the client's objective decides |
| none alive, none withdrew (all died) | `true`, as before |

```plantuml
@startuml
title WithdrawUnit(unit)
start
if (unit is null, dead or withdrawn?) then (yes)
  :return false;
  stop
endif
:clear its tile;
:mark it withdrawn\n(IsAlive() is false from now on);
:OnUnitWithdrawn(unit);
note right: no OnUnitDied, no OnWinnerDeclared
:return true;
stop
@enduml
```

## Battle state history

The unit record's flags byte gets bit 3, **withdrawn** (codec `kFormatVersion` 3). A withdrawn unit is stored like a dead one (a position, not on its tile) plus that bit, and it counts in `GetStateHash()`. A record with a unit both withdrawn and on a tile is refused. Restoring a record from before the withdrawal puts the unit back on its tile, alive; restoring one from after takes it off again. Records live in memory only, so no older version is read.

## Tests

| Test | Covers |
|---|---|
| `Controller.WithdrawUnitTest` | the unit leaves its tile and the live and actable units, keeps its health, is withdrawn and not alive; one `OnUnitWithdrawn`, no `OnUnitDied`; it cannot move, wait, attack or be targeted; its tile can be taken; a second withdraw, a null unit and a dead unit are refused |
| `Controller.WithdrawIsNotADefeatTest` | every player unit withdrew: no winner and no winner event; still none when one more dies |
| `History.WithdrawnUnitRestoreTest` | withdrawing changes the hash; restoring before puts the unit back on its tile with its health (and it can withdraw again); restoring after takes it off again; hashes match the records |

Each test was shown failing with the feature broken: no withdrawn flag, the unit left on its tile, a withdrawn team counted as defeated, the codec not storing or not applying the bit, `IsAlive` ignoring the flag. Two of those breaks (no flag, `IsAlive` ignoring it) make the test runner stop on the grid's assert (the second `WithdrawUnit` clears a tile that is no longer the unit's), so the suite fails with a crash instead of a failed check.
