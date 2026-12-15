# 13 Line of fire: sight-blocking tiles

Status: **implemented**. Depends on nothing new (`FGrid`, `FBattleQueries`, `FBattleController`, the battle state history of 12). Asked for by the game's feature 28 (`BattlefieldGame/docs/features/28-cover-and-line-of-fire.md`, cover and line of fire).

Before this feature a weapon could hit every tile whose distance was inside its range band, through walls and around corners, and the only sight check (`HasLineOfSight`, used for vision) was blocked by `weight < 0`, so a river blocked sight like a wall. The client needs tiles that **block shots** without that being tied to movement: a pillar blocks both, a river blocks movement only, a low wall neither (the game makes it cover in Lua).

The DLL still knows no game design: it stores one flag per tile and answers "is there a line of fire". What a pillar is, which tiles block, and whether a battle uses the rule are the client's choice.

## API

| Call | Meaning |
|---|---|
| `FTileData::blocksSight` | Per-tile flag, `false` by default. Independent of `weight` and `tag`; `SetTile`, `SetTileWeight` and `SetTileTag` leave it alone. |
| `FGrid::SetTileBlocksSight(x, y, bool)` / `BlocksSight(x, y)` | Set / read it. Out-of-bounds: ignored / `false`. |
| `FGrid::HasLineOfFire(from, to)` | The rule below. `false` when a tile is outside the grid. |
| `FGrid::SetLineOfFireEnabled(bool)` / `IsLineOfFireEnabled()` | Off by default. When on, `FBattleQueries::GetAttackArea`, `GetAttackableTargets`, `GetAttackableTargetsFrom` and `FBattleController::AttackUnitWithWeapon` leave out targets without line of fire. A new `FGrid` (a new battle) starts with it off. |

`HasLineOfSight`, `GetVisibleTiles` and the vision queries are unchanged.

## The rule

A straight segment from the centre of `from` to the centre of `to`:

1. It is blocked when it passes through the **inside** of a tile that blocks sight. The two end tiles never block.
2. When it runs exactly through a grid **corner**, it touches the two tiles beside it there without entering them; it is blocked only when **both** block sight (a single pillar can be shot past, two diagonal pillars close the gap).
3. Units never block. (A client that wants units in the way to matter, as cover for instance, asks
   `FGrid::GetTilesOnLine` which tiles the shot passes through: [35](../35-occlusion-and-stray-hit.md).)

The test is exact (integers in doubled coordinates, fractions compared by cross-multiplying, no floating point), so it is **symmetric**: `HasLineOfFire(a, b) == HasLineOfFire(b, a)`. A one-way Bresenham walk is not, which would let a unit be shot by someone it cannot hit back.

```plantuml
@startuml
title HasLineOfFire(from, to)
start
if (from or to outside the grid?) then (yes)
  :false;
  stop
endif
:segment from centre to centre\n(doubled integer coordinates);
while (each sight-blocking tile in the bounding box,\nnot an end tile) is (next)
  if (segment enters its inside\n(open slab test on x and y)?) then (yes)
    :false;
    stop
  endif
endwhile (done)
while (each grid corner exactly on the segment) is (next)
  if (both side tiles block sight?) then (yes)
    :false;
    stop
  endif
endwhile (done)
:true;
stop
@enduml
```

Example: shooter `A` at (5,5), pillar `|` at (5,4), range 1-3. `-` = in range but in the shadow.

```
. . x x x . .
. x x x x x .
x x x A x x x
. x x | x x .
. . - - - . .
. . . - . . .
```

## Battle state history

The tile layer of a record (12) now stores a flags byte per tile (bit 0: blocks sight), so a restore brings the flags back and `GetStateHash` changes with them. `FBattleStateCodec::kFormatVersion` is now **2**. Records live in memory only, so a version 1 record can never be read and no conversion is kept.

## Tests

| Test | Covers |
|---|---|
| `Grid.LineOfFireOpenGridTest` | an empty grid sees everywhere, an impassable tile does not block fire, outside tiles are refused, the option is off by default |
| `Grid.LineOfFireSightFlagTest` | the flag is set and cleared, does not change weight or movement, `SetTile` keeps it, out-of-bounds is ignored |
| `Grid.LineOfFirePillarShadowTest` | the shadow of the example above; a pillar further away casts a narrower shadow |
| `Grid.LineOfFireCornerRuleTest` | one pillar at a corner does not block, two diagonal pillars do (both ways), a pillar on the diagonal does |
| `Grid.LineOfFireIsSymmetricTest` | 10 000 pairs on a grid with scattered pillars: A sees B exactly when B sees A |
| `Query.AttackAreaLineOfFireTest` | the option cuts exactly the 4 shadow tiles from `GetAttackArea`, and the area depends on the tile it is worked out from |
| `Query.AttackableTargetsLineOfFireTest` | a hidden enemy is not a target with the option on, is one with it off, and is one again from another tile |
| `Controller.AttackBlockedByLineOfFireTest` | `AttackUnitWithWeapon` refuses a strike through a pillar (no damage, no AP spent) with the option on, allows it with the option off |
| `History.TileSightFlagRestoreTest` | the flag changes the state hash and comes back with a restore |

Each test was checked against a broken build: making `HasLineOfFire` always true, removing the corner rule, ignoring the option in the attack area or in the strike, and not storing or not restoring the flag in the codec each make at least one of these tests fail.
