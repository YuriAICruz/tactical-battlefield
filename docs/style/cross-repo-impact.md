# Cross-repo impact scan: Google C++ naming

Scope: read-only scan. No project files were edited. Repos:
- DLL: `E:/Projects/cpp/BattlefieldCpp` (public API in `Battlefield/Public/**`, test C API in `BattlefieldTests/Public/BattlefieldTests.h`)
- Game: `E:/Projects/cpp/BattlefieldGame` (consumes the DLL via `Core/Private/Battle.h`, `Core/Private/Game.cpp`, `Core/Private/LuaApi.cpp`; tests in `Tests/`)

Counting method: `grep -rhoE "\bSYM\b"` (occurrences, not lines). DLL counts cover `Battlefield/Public`, `Battlefield/Private`, `BattlefieldTests`. Game counts cover `Core`, `Terminal`, `Headless`, `Tests`. Member-access counts use `(\.|->)SYM\b`. Counts for generic names (`Clear`, `Wait`, `Write`, `GetDistance`, `GetWidth`, `GetUnitPosition`, `IsAlive`) may include Game-local helpers with the same name, so treat Game numbers for those as upper bounds.

Note: `BattlefieldCpp/dist/` holds an installed copy of the DLL headers and is what the Game build consumes (`BattlefieldGame/CMakeLists.txt:20`). It is a build artifact, not tracked, and was not scanned.

---

## 1. Public symbol inventory (DLL)

### 1a. Types (F/E/I prefixed, plus unprefixed)

| Kind | Symbol | File:line | Exported (BATTLEFIELD_API) |
|---|---|---|---|
| class | FBattleController | Public/Core/BattleController.h:13 | yes |
| struct (nested) | FBattleController::FUnitData | Public/Core/BattleController.h:16 | yes |
| struct (nested) | FBattleController::FBattleStartData | Public/Core/BattleController.h:28 | yes |
| class | FBaseUnit | Public/Core/BaseUnit.h:17 | yes |
| struct (nested) | FBaseUnit::FTurnResources / FCombatStats / FCombatWeapon | Public/Core/BaseUnit.h:20,35,56 | no (header-only, inside exported class) |
| class | FGridEntity | Public/Core/GridEntity.h:5 | yes |
| class | FGrid | Public/Core/Grid.h:9 | yes |
| struct (nested) | FGrid::FGridCoordinate | Public/Core/Grid.h:12 | no (header-only) |
| struct (nested) | FGrid::FTileData | Public/Core/Grid.h:58 | no (header-only) |
| class | FTeamSystem | Public/Core/TeamSystem.h:6 | yes |
| class | FTroupe | Public/Core/Troupe.h:11 | yes |
| class | FBattlefieldData | Public/Core/BattlefieldData.h:7 | yes |
| class | FBattleQueries | Public/Core/BattleQueries.h:12 | yes |
| class | TeamSystemHelper (no prefix) | Public/Core/TeamSystemHelper.h:6 | no |
| struct | FActionDef | Public/Core/Action.h:9 | yes |
| struct | FWeaponDef | Public/Core/Weapon.h:6 | yes |
| class | FBaseStatusEffect | Public/Core/StatusEffects/BaseStatusEffect.h:6 | yes |
| class | FStatusEffect | Public/Core/StatusEffects/StatusEffect.h:5 | yes |
| struct | FAttackResult | Public/Events/AttackResult.h:3 | no (header-only) |
| class | FBaseEvent | Public/Events/BaseEvent.h:4 | no |
| class | FBattleAttackEvent | Public/Events/BattleAttackEvent.h:5 | no |
| class | FBattleDamageEvent | Public/Events/BattleDamageEvent.h:5 | no |
| class | FBattleHealedEvent | Public/Events/BattleHealedEvent.h:5 | no |
| class | FBattleMoveEvent | Public/Events/BattleMoveEvent.h:5 | no |
| class | FBattleHealEvent | Public/Events/FBattleHealEvent.h:5 | no |
| alias | BattleHealEvent = FBattleHealEvent | Public/Events/FBattleHealEvent.h:23 | no |
| class | FGridMath | Public/Math/GridMath.h:8 | yes |
| struct | FVector / FUintVector / FMath | Public/Math/Vector.h:3,50,63 | no (header-only) |
| class | FBattlefieldLog | Public/Platform/BattlefieldLog.h:16 | yes |
| enum class | ETeams : uint8 | Public/Enums/Teams.h:4 | no (header-only; values are ABI-visible in signatures) |
| enum class | EBattleAction : uint8 | Public/Enums/BattleAction.h:4 | no |
| enum class | ELogVerbosity : uint8 | Public/Platform/BattlefieldLog.h:4 | no |
| alias | FName = std::string | Public/Platform/CoreTypes.h:54 | no |
| alias | FLogSink = void(*)(ELogVerbosity, const char*) | Public/Platform/BattlefieldLog.h:12 | no |
| typedef | BFT_ResultCallback | BattlefieldTests/Public/BattlefieldTests.h:21 | yes (C ABI) |
| aliases | int8..uint64 (using) | Public/Platform/CoreTypes.h:41-48 | no |

Totals: 54 F/E/I-prefixed type declarations in `Public/` (grep). 16 declarations carry `BATTLEFIELD_API` (counting the two nested structs). 13 enumerators (ETeams 4, EBattleAction 4, ELogVerbosity 3, plus `Length` sentinels).

### 1b. Methods, callbacks and public data

- `FBattleController`: about 30 public methods (`SpawnUnit`, `MoveUnit`, `MoveUnitRaw`, `AttackUnitWithWeapon`, `PreviewAttack`, `AttackUnitRaw`, `HealUnitRaw`, `GetTurnNumber`, `ApplyStatus` (static), `RemoveStatus` (static), `GetStatus` (static), `HasStatus` (static), `RegisterAction`, `UnregisterAction`, `GetActions`, `PerformAction`, `DoUnitAction`, `WaitUnit`, `SetRequireWait`, `GetRequireWait`, `StartBattle`, `EndTurn`, `GetQueryController`, `GetGrid`). Public callbacks (`std::function` members, `Public/Core/BattleController.h:34-62`): `OnBattleStarted`, `OnBattleEnded`, `OnWinnerDeclared`, `OnTurnStarted`, `OnTurnEnded`, `OnUnitSpawned`, `OnUnitMoved`, `OnUnitDidAttacked`, `OnUnitDidHealed`, `OnUnitActionPerformed`, `OnActionPerformed`, `OnUnitWaited`, `OnUnitDamaged`, `OnUnitHealed`, `OnUnitDied`, `OnStatusAdded`, `OnStatusRemoved`, `OnStatusTriggered`, `OnResolveAttack`.
- `FBaseUnit`: about 60 public methods and 6 callbacks (`OnDeath`, `OnReceiveDamage`, `OnReceivedHeal`, `OnStatusAdded`, `OnStatusRemoved`, `OnStatusTriggered`), `Public/Core/BaseUnit.h:63-150`.
- `FGrid`: about 35 methods (`BaseUnit.h` is not involved). Declarations at `Public/Core/Grid.h:85-127`.
- `FBattleQueries`: 30 methods, `Public/Core/BattleQueries.h:24-61`.
- `FTeamSystem`, `FTroupe`, `FBattlefieldData`, `FBaseStatusEffect`, `FStatusEffect`, `FGridMath`, `FBattlefieldLog`: 4 to 12 methods each.
- Public data members (struct-style): `FActionDef` (id, name, apCost, endsUnitTurn, canUse, getTargets, execute), `FWeaponDef` (id, name, minRange, maxRange, baseDamage, apCost, typeTag, properties), `FAttackResult` (damage, hit, critical, userValue), `FBattleAttackEvent` (Attacker, Target, Damage, Hit, Critical, UserValue), `FBattleDamageEvent` (Target, Damage), `FBattleHealedEvent` (Target, Value), `FBattleHealEvent` (Attacker, Target, Value), `FBattleMoveEvent` (Unit, From, To), `FBattleController::FUnitData` (name, team, combatStats, turnResources, weapon, position, attributes, weapons), `FBattleStartData` (units), `FGridCoordinate` (x, y), `FVector` (X, Y, Z), `FUintVector` (X, Y, Z), `FTileData` (coord, weight, tag, unit).
- Macro-like: `BATTLEFIELD_API` (`Public/Platform/CoreTypes.h:25-33`), `BF_LOG` (`Public/Platform/BattlefieldLog.h:27`), `BATTLEFIELDTESTS_API` (`BattlefieldTests/Public/BattlefieldTests.h:8-10`).
- Constants and free functions: `AllAction`, `AllTeams`, `kDefaultActionId` (`Public/Core/Action.h:25`), `MAX_EFFECTS_PER_UNIT` (`Public/Core/BaseUnit.h:13`), `FGrid::kImpassableWeight`, `InvertAction`, `ActionHasFlag`, `ActionAddFlag`, `Invert`, `HasFlag`, `TeamSystemHelper::IsHostile`, `FMath::FloorToInt`, `FMath::IsNearlyEqual`.
- C API (exported, `extern "C"`): `BFT_GetTestCount`, `BFT_GetTestName`, `BFT_RunTests`, `BFT_SetVerboseLog` (`BattlefieldTests/Public/BattlefieldTests.h:24-34`, definitions in `BattlefieldTests/Private/Framework/TestExports.cpp:34,39,49,103`).

### 1c. Macros in test names (internal, but they leak into exported output)

- `IMPLEMENT_SIMPLE_AUTOMATION_TEST` (`BattlefieldTests/Private/Framework/AutomationShim.h:210`) builds names from `#ClassName`. Five test files use the prefix `"Hellmarch.Battlefield.<Area>."`: `ActorTests.cpp:15`, `BattlefieldControllerTests.cpp:9`, `BattlefieldFlowTests.cpp:36`, `BattlefieldQueryTests.cpp:27`, `GridTests.cpp:14`.

---

## 2. Usage table

Symbols are sorted by kind. Proposed names follow Google C++ style: types CamelCase with no F/E/I prefix, enumerators kCamelCase, constants kCamelCase, members `name_`, struct data members plain snake_case, functions CamelCase (already compliant).

### 2a. Types, macros, free symbols

| Symbol | Kind | DLL uses | Game uses | Proposed Google name | Exported across DLL boundary |
|---|---|---|---|---|---|
| FBaseUnit | class | 581 | 114 | BaseUnit | yes |
| FGrid | class | 492 | 40 | Grid | yes |
| FGridCoordinate (FGrid::) | nested struct | 322 | 31 | GridCoordinate | no (header-only, inside FGrid) |
| FBattleController | class | 171 | 7 | BattleController | yes |
| ETeams | enum class | 363 | 38 | Team | no (header-only) |
| FBattleQueries | class | 67 | 2 | BattleQueries | yes |
| FGridEntity | class | 64 | 6 | GridEntity | yes |
| FName (alias) | alias | 58 | 2 | remove alias or `Name` | no |
| FTeamSystem | class | 42 | 0 | TeamSystem | yes |
| FTroupe | class | 42 | 0 | Troupe | yes |
| FWeaponDef | struct | 40 | 14 | WeaponDef | yes |
| FActionDef | struct | 31 | 12 | ActionDef | yes |
| FTileData (FGrid::) | nested struct | 31 | 0 | TileData | no |
| FBaseStatusEffect | class | 37 | 0 | BaseStatusEffect | yes |
| FVector | struct | 48 | 0 | Vector | no |
| FGridMath | class | 26 | 0 | GridMath | yes |
| FBattleStartData | struct | 17 | 0 | BattleStartData | yes |
| FCombatWeapon (FBaseUnit::) | nested struct | 19 | 1 | CombatWeapon | no |
| FAttackResult | struct | 22 | 4 | AttackResult | no (header-only) |
| FUintVector | struct | 19 | 0 | UintVector | no |
| EBattleAction | enum class | 29 | 0 | BattleAction | no |
| FBattleAttackEvent | class | 13 | 1 | BattleAttackEvent | no (header-only) |
| FBattlefieldData | class | 9 | 0 | BattlefieldData | yes |
| FBattleHealEvent | class | 10 | 0 | BattleHealEvent | no |
| FBattleDamageEvent | class | 7 | 0 | BattleDamageEvent | no |
| FBattleMoveEvent | class | 5 | 1 | BattleMoveEvent | no |
| FBattleHealedEvent | class | 3 | 1 | BattleHealedEvent | no |
| FBaseEvent | class | 6 | 0 | BaseEvent | no |
| FStatusEffect | class | 5 | 0 | StatusEffect | yes |
| FMath | struct | 7 | 0 | Math | no |
| FLogSink (alias) | alias | 7 | 0 | LogSink | no |
| FBattlefieldLog | class | 6 | 2 | Log | yes |
| ELogVerbosity | enum class | 8 | 1 | LogVerbosity | no |
| TeamSystemHelper | class | 7 | 0 | TeamSystemHelper (already compliant) | no |
| FCombatStats (FBaseUnit::) | nested struct | 13 | 1 | CombatStats | no |
| FTurnResources (FBaseUnit::) | nested struct | 17 | 1 | TurnResources | no |
| FUnitData (BattleController::) | nested struct | 6 | 0 | UnitData | yes |
| BattleHealEvent (alias) | alias | 4 | 0 | remove (duplicate of FBattleHealEvent) | no |
| ETeams::Player | enumerator | 170 | 14 | kPlayer | no |
| ETeams::Enemy | enumerator | 94 | 6 | kEnemy | no |
| ETeams::Null | enumerator | 19 | 3 | kNull | no |
| ETeams::Neutral | enumerator | 7 | 2 | kNeutral | no |
| EBattleAction::Move / Attack / DoActions | enumerator | 3 / 3 / 3 | 0 | kMove / kAttack / kDoActions | no |
| ELogVerbosity::Warning / Error | enumerator | 1 / 1 | 0 | kWarning / kError | no |
| AllTeams | constant | 2 | 1 | kAllTeams | no |
| AllAction | constant | 2 | 0 | kAllAction | no |
| kDefaultActionId | constant | 3 | 0 | (already kCamelCase) | no |
| MAX_EFFECTS_PER_UNIT | constant | 10 | 0 | kMaxEffectsPerUnit | no |
| FGrid::kImpassableWeight | constant | 6 | 0 | (already kCamelCase) | no |
| InvertAction / ActionHasFlag / ActionAddFlag / Invert / HasFlag | free functions | 4 / 4 / 4 / 7 / 3 | 0 / 0 / 0 / 0 / 1 | keep CamelCase | no |
| BF_LOG | macro | 11 | 3 | keep (macro: UPPER_CASE) | no |
| BATTLEFIELD_API | macro | 20 | 0 | keep (export macro) | yes (mechanism) |
| BATTLEFIELD_EXPORTS / BATTLEFIELD_STATIC | macro | 2 / 2 | 0 | keep | no |
| BATTLEFIELDTESTS_API | macro | 11 | 0 | keep | yes (mechanism) |
| BFT_GetTestCount / BFT_GetTestName / BFT_RunTests / BFT_SetVerboseLog / BFT_ResultCallback | C ABI | 3 each (tests and docs) | 0 | keep, exempt | yes (extern "C" symbols) |

The Game uses of `FBattleController` (7) and `FBattleQueries` (2) go through `Core/Private/Battle.h` and `Game.cpp`, not through the test binaries.

### 2b. Top 40 methods and fields (by total uses)

Name fits Google's CamelCase function rule in all 40 cases, so no rename is needed; only the stated owners change if their types are renamed.

| # | Method | DLL uses | Game uses | Proposed | Exported |
|---|---|---|---|---|---|
| 1 | SpawnUnit | 172 | 1 | keep | yes |
| 2 | GetQueryController | 61 | 1 | keep | yes |
| 3 | AttackUnitWithWeapon | 44 | 1 | keep | yes |
| 4 | MoveUnitToTile | 44 | 0 | keep | yes (FGrid) |
| 5 | GetUnitPosition | 41 | 16 (upper bound) | keep | yes |
| 6 | IsAlive | 26 | 17 (upper bound) | keep | yes |
| 7 | GetActionPoints | 38 | 2 | keep | yes |
| 8 | IsValid | 36 | 2 | keep | yes |
| 9 | EndTurn | 30 | 5 | keep | yes |
| 10 | GetHealth | 29 | 4 | keep | yes |
| 11 | AddStatusEffect | 27 | 0 | keep | yes |
| 12 | ReceiveDamage | 25 | 1 | keep | yes |
| 13 | StartBattle | 24 | 0 | keep | yes |
| 14 | HasWinner | 23 | 1 | keep | yes |
| 15 | MoveUnit | 22 | 3 | keep | yes |
| 16 | HasWaited | 21 | 6 | keep | yes |
| 17 | CanAct | 21 | 3 | keep | yes |
| 18 | GetTeam | 20 | 7 | keep | yes |
| 19 | WaitUnit | 20 | 3 | keep | yes |
| 20 | GetUnitAt | 20 | 2 | keep | yes |
| 21 | GetWeightedNeighbours | 20 | 1 | keep | yes |
| 22 | GetEquippedWeapon | 19 | 6 | keep | yes |
| 23 | GetCurrentTeam | 19 | 2 | keep | yes |
| 24 | RegisterAction | 19 | 2 | keep | yes |
| 25 | SetWeapons | 19 | 0 | keep | yes |
| 26 | GetPath | 18 | 0 | keep | yes |
| 27 | PerformAction | 17 | 3 | keep | yes |
| 28 | CanDoAction | 17 | 0 | keep | yes |
| 29 | TryGetTile | 17 | 0 | keep | yes |
| 30 | GetMaxHealth | 16 | 4 | keep | yes |
| 31 | IsBlocked | 16 | 0 | keep | yes |
| 32 | GetMovementPoints | 15 | 5 | keep | yes |
| 33 | SpendActionPoints | 15 | 0 | keep | yes |
| 34 | GetAttribute | 13 | 4 | keep | yes |
| 35 | GetTileTag | 13 | 2 | keep | yes |
| 36 | GetWinner | 13 | 1 | keep | yes |
| 37 | GetNeighbours | 13 | 0 | keep | yes |
| 38 | HasLineOfSight | 13 | 0 | keep | yes |
| 39 | OnStatusAdded | 13 | 0 | keep | yes |
| 40 | SetTeam | 13 | 0 | keep | yes |

Callbacks and data members:

| Symbol | Kind | DLL uses | Game uses | Proposed | Exported |
|---|---|---|---|---|---|
| OnResolveAttack | std::function member | 24 | 4 | keep (callback names are CamelCase) | yes |
| OnUnitDidAttacked | std::function member | 11 | 2 | keep | yes |
| OnUnitDamaged / OnStatusAdded (BaseUnit) | std::function member | 11 / 13 | 0 | keep | yes |
| Attacker / Target / Damage / Hit / Critical / UserValue | public data | 3 / 4 / 6 / 3 / 2 / 3 | 1 / 2 / 1 / 1 / 1 / 1 | attacker / target / damage / hit / critical / user_value | no (header-only struct) |
| minRange / maxRange / baseDamage / apCost / typeTag / properties | FWeaponDef data | 4 / 6 / 8 / 16 / 2 / 3 | 6 / 5 / 2 / 3 / 2 / 6 | min_range / max_range / base_damage / ap_cost / type_tag / properties | yes (struct) |
| canUse / getTargets / execute / endsUnitTurn | FActionDef data | 6 / 2 / 7 / 2 | 1 / 7 / 1 / 1 | can_use / get_targets / execute / ends_unit_turn | yes (struct) |
| mpGrid, mTeam, mUnitId, mActions (private) | private members | 0 to 3 | 0 | snake_case with trailing `_` (mpGrid becomes grid_) | no (layout unchanged, name only) |

Notes on the table:
- `GetUnitPosition`, `IsAlive`, `Clear`, `Wait`, `Write`, `GetWidth`, `GetHeight`, `GetDistance` have names that may also exist on Game-local types. Game counts for these are upper bounds.
- Counts from the DLL side include `BattlefieldTests` only through the `Tests` tree, not through `dist/`.
- The DLL has about 214 occurrences of `m[A-Z]` member names in `Battlefield/Private/*.cpp` and 39 unique `m`-prefixed members in `Public/`.

---

## 3. C++ names leaking outside C++

Each item is behaviour-visible or external-contract-visible unless noted.

### 3a. Lua, scripts and bindings

| # | Location | Leak | Behaviour-visible? |
|---|---|---|---|
| L1 | `BattlefieldGame/Core/Private/LuaApi.cpp:1123-1134` | `TeamToString`/`TeamFromString` map `ETeams::Player/Enemy/Neutral` to Lua strings `"player"`, `"enemy"`, `"neutral"`. Renaming enumerators (`Player` to `kPlayer`) does not change the Lua strings, since the mapping is explicit. | Yes, if the mapping is removed or changed. Enumerator rename is safe while the switch stays. |
| L2 | `BattlefieldGame/Core/Private/LuaApi.cpp:379` | `team == ETeams::Player ? "bright_blue" : "bright_red"` default colour per team. Behaviour is defined here. | Source only. |
| L3 | `BattlefieldGame/scripts/main.lua:76-77`, `scripts/rules/objective.lua:9,11,14,15`, `scripts/rules/progression.lua:62,78`, `scripts/editor/serialize.lua:55`, `scripts/editor/validate.lua:42` | Lua scripts key on `"player"`/`"enemy"` strings. Not C++ identifiers, but they are the public scripting contract. | Yes. Not affected by C++ renames, only by changes to the L1 mapping. |
| L4 | `BattlefieldGame/scripts/tests/*.lua` (150 string sites in total: ai_test 24, bindings_test 33, combat_test 30, progression_test 44, data_test 6, editor_test 3) | Same team strings in tests. | Yes, as L3. |
| L5 | `BattlefieldGame/Core/Private/LuaApi.cpp:16` | Lua metatable name `"bf.unit"` (`kUnitMeta`). Not derived from C++ names. | No. |
| L6 | `BattlefieldGame/Core/Private/LuaApi.cpp:1029-1030, 1369-1370` | Event names `unit_moved`, `unit_attacked` and so on. These mirror the Game's event enum, not the DLL's. | No. |
| L7 | `BattlefieldGame/Core/Private/LuaApi.cpp` (table of 36 `bf.*` functions, from `log` at line 1061 to `clear_handlers` at line 1096) | Lua API names are snake_case and are unaffected by C++ names. Not a leak. | No. |

### 3b. Docs (rename requires doc updates in the same commit, per CLAUDE.md)

| # | Location | Leak |
|---|---|---|
| D1 | `BattlefieldGame/docs/README.md:231-242` | C++ sample code with `FGrid`, `FBattleController`, `FBaseUnit`, `FWeaponDef`, `FAttackResult`, `OnResolveAttack`, `AttackUnitWithWeapon`, `RegisterAction`. |
| D2 | `BattlefieldGame/docs/architecture.md:30, 74` | `FBattleController`, `OnResolveAttack`. |
| D3 | `BattlefieldGame/docs/README.md` (22 F/E-name mentions in total), `docs/architecture.md` (7), `docs/lua/01-getting-started.md` (1), `docs/lua/03-maps.md` (2), `docs/lua/08-tests.md` (4) | Counted with `grep -cE` on the F/E pattern. |
| D4 | `BattlefieldCpp/docs/architecture.puml:8-87` | PlantUML class diagram names: `FBattleController`, `FBaseUnit`, `FGrid`, `FWeaponDef`, `FActionDef`, `FAttackResult`, `FBattleAttackEvent`, `FBaseStatusEffect`, `OnResolveAttack`. Must be updated with the rename. |
| D5 | `BattlefieldCpp/docs/architecture.md` (55 F-name mentions), `docs/extension-points.md` (25), `docs/README.md` (16), `docs/gameplay-rules.md` (18), `docs/unreal-port-notes.md` (11), `docs/testing.md` (8), `docs/features/*.md` (about 100 in total) | Counted with `grep -cE`. |
| D6 | `BattlefieldCpp/docs/testing.md:36-49` | C API signatures and a ctypes example that calls `BFT_RunTests`, `BFT_GetTestCount`, `BFT_GetTestName`. External contract, see E3. |
| D7 | `BattlefieldCpp/docs/unreal-port-notes.md:11-19, 41-48` | Documents the parity with the Unreal module (`FName`, `FVector`, `FUintVector`, `FGrid::MoveUnitToTile`, `FTeamSystem::RemoveActor`). The Unreal consumers in `Source/Hellmarch/...` still use the original names (line 33-35), so a rename here breaks port parity. |

### 3c. Log messages (BF_LOG strings containing C++ class/method names)

| # | Location | Leak |
|---|---|---|
| M1 | `BattlefieldCpp/Battlefield/Private/Core/BattleController.cpp:25, 35, 53, 513, 520` | Messages start with `FBattleController/SpawnUnit:` and `FBattleController/StartBattle:`. |
| M2 | `BattlefieldCpp/Battlefield/Private/Core/Grid.cpp:658, 686, 692, 705, 718` | Messages start with `FGrid/GetUnitPosition:` and `FGrid/MoveUnitToTile:`. |
| M3 | Game test capture | `BattlefieldGame/Tests/InternalTests.cpp:50-52, 229-231` captures log messages through `FBattlefieldLog::SetSink`, but only asserts on the Lua-side message `"hello from lua"`. Current tests do not depend on the C++ prefix. |

Log text is not a contract today, but a rename of `FBattleController` changes what appears in any user's logs. Treat as behaviour-visible (low severity).

### 3d. Serialized data (recordings and maps)

| # | Location | Finding |
|---|---|---|
| S1 | `BattlefieldGame/Tests/recordings/*.bfrec`, `Tests/bad_recordings/wrong_expect.bfrec`, `Tests/playthrough_*.txt` | No C++ identifiers and no numeric enum values found. Headers carry `#! map`, `#! seed`, `#! scripts <hash>`, `#! expect`. Not affected by C++ renames. |
| S2 | `BattlefieldGame/Headless/Private/Recording.cpp:152` and `:200-215` | `#! scripts <hash>` is computed by `HashScripts()` over every `.lua` file in `scripts/`. Any edit to `scripts/**/*.lua` (including comments) changes the hash, so existing recordings would need `--update-expect`. Doc comments in scripts must not be touched accidentally. |
| S3 | `BattlefieldGame/scripts/maps/*.lua` | Map files use team strings only (see L3). No C++ names. |
| S4 | `BattlefieldGame/Headless/Private/Recording.cpp:104` | `static_cast<int>(version)`: the recording version is an integer, not an enum. Not affected. |

### 3e. Export names and link-level contracts

| # | Location | Finding |
|---|---|---|
| E1 | 16 declarations with `BATTLEFIELD_API` (listed in section 1a) | MSVC exports are decorated names that contain class and method names (for example `?SpawnUnit@FBattleController@@...`). Renaming a class or an exported method changes the export table of `Battlefield.dll`. Any consumer that was built against the old headers breaks at link time. |
| E2 | No `.def` file exists in either repo (`ls *.def` returned nothing). Exports come only from `__declspec(dllexport)` through `BATTLEFIELD_API` (`Public/Platform/CoreTypes.h:25-33`). | The export list is generated from the headers. |
| E3 | `BattlefieldTests/Public/BattlefieldTests.h:24-34` and `BattlefieldTests/Private/Framework/TestExports.cpp:34,39,49,103` | `extern "C"` names `BFT_*` are unmangled exports. Renaming them breaks ctypes/P-Invoke consumers (`docs/testing.md:46-49`) and `BattlefieldTests/Runner/main.cpp:64, 79-86`. Keep and exempt. |
| E4 | `BattlefieldTests/Private/Tests/*.cpp:9-36` via `IMPLEMENT_SIMPLE_AUTOMATION_TEST` (`AutomationShim.h:210`) | `BFT_GetTestName` returns `"Hellmarch.Battlefield.<Area>.<ClassName>"` built from `#ClassName`. Renaming a test class changes the name that `BFT_RunTests(filter)` matches. A filter string in CI would silently match nothing. Behaviour-visible. |
| E5 | `BattlefieldGame/CMakeLists.txt:20` and `Core/CMakeLists.txt:25-30` | Game links to `BattlefieldCpp/dist/lib/cmake/Battlefield`. Renames take effect in Game only after `Generate.sh Release install` (`BattlefieldCpp/Generate.sh:26`). |
| E6 | `BattlefieldCpp/Battlefield/CMakeLists.txt:21-22` | DLL file name `Battlefield.dll` (and `Battlefieldd.dll` in Debug). Not affected by C++ names. |

### 3f. Summary of leaks

- Behaviour-visible and must be handled: E1 (export ABI), E3 and E4 (test C API and test names), L1 (team-string mapping), L3 and L4 (Lua team strings, not renamed but must not drift), S2 (scripts hash).
- Documentation and diagram leaks, must be updated with the rename: D1 to D7 (about 180 F/E-name mentions across the two repos).
- Log text leaks, low severity: M1 and M2 (10 BF_LOG call sites, 5 in each file).

---

## 4. Rename ordering constraints

### 4a. Must be atomic across both repos (one change set, same commit window)

| Group | Why | Symbols |
|---|---|---|
| Exported class and method renames | Game links against the installed DLL. Exported decorated names change. | BattleController, BaseUnit, Grid, GridEntity, BattleQueries, ActionDef, WeaponDef, AttackResult (header-only, but it is in the exported callback signature), BattlefieldLog |
| Team enum and enumerators | Game `ToApi` (`Core/Private/Game.cpp:51`) and `LuaApi.cpp:1121-1134` switch on `ETeams::*`. | Team, kPlayer, kEnemy, kNeutral, kNull |
| Log sink type | Game test installs a sink (`Tests/InternalTests.cpp:50, 229`). | LogVerbosity, LogSink |
| Public name aliases used by Game | Game uses `FName` (2 sites) and `FGridCoordinate` (31 sites). | Name, GridCoordinate |

### 4b. Can use temporary compatibility aliases (deprecation window)

| Group | Mechanism | Caveat |
|---|---|---|
| Type renames (BattleController, BaseUnit, Grid, ActionDef, WeaponDef, GridCoordinate, Team) | `using FBaseUnit [[deprecated]] = BaseUnit;` in a `Public/Compat/Legacy.h`. | Aliases do not change mangled names, so the DLL build must be the new one. Old exports are gone after the rename. |
| Enumerators (ETeams::Player to kPlayer) | `inline constexpr` aliases are not possible for `enum class` values. Use a constant table, or keep both enumerators (a second name with the same value). | Adds source-level churn in the Game (38 uses). |
| Free functions (InvertAction, Invert, HasFlag) | Keep names; they already match CamelCase. | None. |
| Macros (BF_LOG, BATTLEFIELD_API) | Keep. | None. |
| BattleHealEvent alias | Remove; it duplicates FBattleHealEvent (4 DLL uses, 0 Game). | None. |

### 4c. Safe in one repo only

| Repo | Scope | Why it is safe |
|---|---|---|
| DLL | `Battlefield/Private/**/*.cpp` locals, file-local helpers, implementation details | No export, no header change. |
| DLL | Private member names (mpGrid, mTeam, mActions, mUnitId and similar, 39 unique m-names in Public) | Names do not change the layout. Source-only. Rebuild both repos anyway because `dist/` is re-installed. |
| DLL | `BattlefieldTests/Private/**` (test class names, helper names) | Renaming a test class changes BFT names (E4). Safe only if the test filter strings are updated in CI and docs. |
| Game | `Core/Private`, `Terminal`, `Headless`, `Tests` internal types (FGame, FScreen, FRecording, and so on) | Game-owned names, not referenced by DLL. |
| Game | `scripts/**/*.lua` | Not C++. Changing scripts changes the recordings hash (S2). |

### 4d. Do NOT rename (exempt)

- `BATTLEFIELD_API`, `BATTLEFIELDTESTS_API`, `BF_LOG`, `BATTLEFIELD_EXPORTS`, `BATTLEFIELD_STATIC`, `BATTLEFIELDTESTS_EXPORTS`: macros.
- `BFT_*` C ABI and `BFT_ResultCallback`.
- `"player"`, `"enemy"`, `"neutral"` Lua strings and `bf.*` Lua function names.
- Recording header keys (`#! map`, `#! seed`, `#! scripts`, `#! expect`).

---

## 5. Proposed clang-tidy configuration and phased plan

### 5a. `.clang-tidy` (readability-identifier-naming)

Verify option names against the installed clang-tidy version (`clang-tidy --dump-config`) before applying. The `*IgnoredRegexp` options and the exclusion filter depend on the clang-tidy release.

```yaml
Checks: 'readability-identifier-naming'
WarningsAsErrors: 'readability-identifier-naming'
HeaderFilterRegex: 'Battlefield/Public/.*'
CheckOptions:
  # Google style
  - { key: readability-identifier-naming.NamespaceCase,          value: lower_case }
  - { key: readability-identifier-naming.ClassCase,              value: CamelCase }
  - { key: readability-identifier-naming.StructCase,             value: CamelCase }
  - { key: readability-identifier-naming.EnumCase,               value: CamelCase }
  - { key: readability-identifier-naming.EnumConstantCase,       value: kCamelCase }
  - { key: readability-identifier-naming.TypeAliasCase,          value: CamelCase }
  - { key: readability-identifier-naming.TypedefCase,            value: CamelCase }
  - { key: readability-identifier-naming.FunctionCase,           value: CamelCase }
  - { key: readability-identifier-naming.MethodCase,             value: CamelCase }
  - { key: readability-identifier-naming.ParameterCase,          value: lower_case }
  - { key: readability-identifier-naming.VariableCase,           value: lower_case }
  - { key: readability-identifier-naming.ConstexprVariableCase,  value: kCamelCase }
  - { key: readability-identifier-naming.GlobalConstantCase,     value: kCamelCase }
  - { key: readability-identifier-naming.StaticConstantCase,     value: kCamelCase }
  - { key: readability-identifier-naming.ConstantCase,           value: kCamelCase }
  - { key: readability-identifier-naming.MacroDefinitionCase,    value: UPPER_CASE }
  - { key: readability-identifier-naming.PublicMemberCase,       value: lower_case }
  - { key: readability-identifier-naming.ProtectedMemberCase,    value: lower_case }
  - { key: readability-identifier-naming.ProtectedMemberSuffix,  value: _ }
  - { key: readability-identifier-naming.PrivateMemberCase,      value: lower_case }
  - { key: readability-identifier-naming.PrivateMemberSuffix,    value: _ }
  # Exemptions for the inherited public API (Unreal-style names, C ABI, macros)
  - { key: readability-identifier-naming.ClassIgnoredRegexp,       value: '^F[A-Z][A-Za-z0-9]*$' }
  - { key: readability-identifier-naming.StructIgnoredRegexp,      value: '^F[A-Z][A-Za-z0-9]*$' }
  - { key: readability-identifier-naming.EnumIgnoredRegexp,        value: '^E[A-Z][A-Za-z0-9]*$' }
  - { key: readability-identifier-naming.EnumConstantIgnoredRegexp, value: '^(None|Null|Player|Enemy|Neutral|Move|Attack|DoActions|Length|Log|Warning|Error)$' }
  - { key: readability-identifier-naming.TypeAliasIgnoredRegexp,   value: '^F[A-Z][A-Za-z0-9]*$' }
  - { key: readability-identifier-naming.MemberIgnoredRegexp,      value: '^[mp][A-Z].*$|^[A-Z][A-Za-z0-9]*$' }
  - { key: readability-identifier-naming.FunctionIgnoredRegexp,    value: '^BFT_.*$' }
  - { key: readability-identifier-naming.MacroDefinitionIgnoredRegexp, value: '^(BATTLEFIELD|BATTLEFIELDTESTS|BF)_.*$' }
  - { key: readability-identifier-naming.GlobalConstantIgnoredRegexp, value: '^(AllTeams|AllAction|MAX_EFFECTS_PER_UNIT)$' }
```

Scope note: the exemptions above are the right behaviour for the public header set (`Battlefield/Public`). To apply the strict Google rules to Private `.cpp` files only, run clang-tidy on `Battlefield/Private` and keep `HeaderFilterRegex: 'Battlefield/Public/.*'` for diagnostics in public headers, or use a second `.clang-tidy` in `Battlefield/Private/` that drops the ignore regexps. `readability-identifier-naming` only reports names it declares in the TU being checked, so public-header names are reported only when the public header is in the header filter.

### 5b. Phased plan

| Phase | Scope | Repos | Gate |
|---|---|---|---|
| 0. Inventory and guard | Land the .clang-tidy above (exemptions only, no renames). Add a compile-time check that the exported names (BFT_*, class names in section 1a) still exist. | DLL | clang-tidy clean on Private. Tests pass (166 per docs/unreal-port-notes.md). |
| 1. Internal-only cleanup | Private `.cpp` locals, helpers, `m`-prefixed private members (`mpGrid` to `grid_`), BattlefieldTests helpers. No header-visible type renames. | DLL (tests), Game (Tests and Core/Private internals) | Both test suites pass. No change to `dist/` exports. Recording hashes unchanged (no `.lua` touched). |
| 2. Docs and log text | Update docs D1 to D7 and the PlantUML diagram. Change the BF_LOG prefixes M1 and M2 to the new names in the same commit as their class rename, or keep the old prefix until phase 3. | DLL, Game | Docs build; diagrams validate with `tools/validate_puml.py` (DLL). |
| 3. Public API rename (atomic) | Rename exported types and enumerators (section 4a). Use the aliases in section 4b for one release. Regenerate `dist/` with `Generate.sh Release install`. Update Game LuaApi `TeamToString`/`TeamFromString` to the new enumerators. | DLL and Game together, one change set | Both test suites green. Recordings still pass (no `.lua` change). Game links against new `dist/`. |
| 4. Remove deprecated aliases | Delete the Legacy.h aliases from section 4b. | DLL | No consumer references the old names. |
| 5. Exempt forever | Keep `BFT_*`, the macros, the Lua strings and the recording keys (section 4d). | — | — |

Rationale for the split: phases 1 and 2 touch no exported symbol and can be merged independently. Phase 3 is the only one that needs two repos in lock-step, because the Game links against the installed DLL.

---

## Key numbers

- Public DLL types: 54 F/E/I-prefixed declarations in `Battlefield/Public/**`. 16 carry `BATTLEFIELD_API`.
- Top-40 methods: all already CamelCase (Google-compliant), so the public method names need no rename. Renames concentrate on types, enumerators, struct data members and parameters (about 33 PascalCase parameter names found heuristically).
- Game uses of DLL types: `FBaseUnit` 114, `FGrid` 40, `ETeams` 38, `FGridCoordinate` 31, `FWeaponDef` 14, `FActionDef` 12, `FBattleController` 7.
- Cross-repo leak count: 7 Lua/script sites (L1 to L4), 7 doc groups (D1 to D7), 9 BF_LOG messages (M1 and M2), 16 exported declarations (E1), 4 BFT C exports (E3), 5 test-name macro sites (E4).
