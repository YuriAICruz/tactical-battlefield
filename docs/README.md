# BattlefieldCpp — Project Description

BattlefieldCpp is the **pure C++20, engine-independent version of the Hellmarch `Battlefield` module**.
It contains the rules of a turn-based, grid-based tactical battle (think XCOM / Fire Emblem style):
units on a square grid, three teams that act in rotation, movement budgets, action points,
weapon attacks, status effects, line of sight and win detection.

The original module lives in `Source/Battlefield` and is built by Unreal Build Tool. Its core logic
never needed the engine (it only used `uint8`/`int32`, `UE_LOG`, `FName` and a few math types), so it
has been transpiled into plain CMake projects that compile to Windows DLLs (and to shared
libraries on other platforms) without Unreal installed.

## The projects

| Project | Output | What it is |
|---|---|---|
| [`Grid/`](../Grid) | `Grid.dll` (+ `GridStandaloneTests.exe`) | The tile grid on its own: tiles, pathing, line of sight and fire, unit placement, `FGridEntity`, `ETeams`, grid↔world maths and a log sink. No dependency on Battlefield. |
| [`Battlefield/`](../Battlefield) | `Battlefield.dll` | The game core: units, teams, battle controller, queries, events. Links `Grid.dll`. |
| [`BattlefieldTests/`](../BattlefieldTests) | `BattlefieldTests.dll` (+ `BattlefieldTestRunner.exe`) | 566 automation tests (the 166 transpiled from `Source/Battlefield/Private/Tests`, the tests added per feature and those of `Economy.dll`, see [testing.md](testing.md)), exposed through a small C API, plus a console host that runs them. |
| [`GridTests/`](../GridTests) | `GridTests.dll` (+ `GridTestRunner.exe`) | The automation tests of `Grid.dll` alone (143 tests, links `Grid` only, see [testing.md](testing.md)), same C API shape and runner flags as `BattlefieldTests`. |
| [`Movement/`](../Movement) | `Movement.dll` | Free walking outside battle. Links `Grid.dll` only. |
| [`MovementTests/`](../MovementTests) | `MovementTests.dll` (+ `MovementTestRunner.exe`) | 98 tests of `Movement.dll`. |
| [`Dialog/`](../Dialog) | `Dialog.dll` | Conversations, see [dialog.md](dialog.md). Depends on nothing. |
| [`DialogTests/`](../DialogTests) | `DialogTests.dll` (+ `DialogTestRunner.exe`) | 94 tests of `Dialog.dll`. |
| [`Economy/`](../Economy) | `Economy.dll` | Resources, accounts and a ledger, see [economy.md](economy.md). Depends on nothing. Its tests are in `BattlefieldTests`. |

```
BattlefieldCpp/
├─ CMakeLists.txt              root build (adds all projects)
├─ docs/                       this documentation
├─ Grid/                       PROJECT 0 – Grid.dll
│  ├─ Public/                  headers shipped to clients (same include paths as before the split)
│  │  ├─ Platform/             GridTypes.h (int32/uint8…, GRID_API), GridLog.h
│  │  ├─ Core/                 Grid.h, GridEntity.h
│  │  ├─ Enums/                ETeams
│  │  └─ Math/                 FVector, FUintVector, FGridMath
│  ├─ Private/                 implementation files
│  └─ Tests/                   GridStandaloneTests: links Grid only
├─ cmake/Warnings.cmake        battlefield_set_warnings(), the compiler warnings of every project
├─ Battlefield/                PROJECT 1 – the DLL
│  ├─ Public/                  headers shipped to clients
│  │  ├─ Platform/             CoreTypes.h (BATTLEFIELD_API, includes GridTypes.h), BattlefieldLog.h
│  │  ├─ Core/                 BaseUnit, BattleController, BattleQueries, TeamSystem, Troupe…
│  │  ├─ Enums/                EBattleAction
│  │  └─ Events/               event payload structs
│  └─ Private/                 implementation files
├─ Movement/, MovementTests/   Movement.dll and its tests
├─ Dialog/, DialogTests/       Dialog.dll and its tests
├─ Economy/                    Economy.dll (tested by BattlefieldTests)
├─ BattlefieldTests/           PROJECT 2 – the tests DLL
│  ├─ Public/BattlefieldTests.h   C API of the DLL
│  ├─ Private/Framework/          automation-test shim + exported entry points
│  ├─ Private/Tests/              Actor, Team, Grid, Controller, Query, Text, Campaign, History, Flow, Spatial and Economy tests
│  └─ Runner/main.cpp             console host for the DLL
└─ GridTests/                  PROJECT 3 – the Grid tests DLL (links Grid only)
   ├─ Public/GridTests.h          C API of the DLL (GT_*)
   ├─ Private/Framework/          copy of the shim (on GridTypes.h) + exported entry points
   ├─ Private/Tests/              Core, Neighbour, Path, Sight, Unit, Math and Log tests + GridTestsHelper.h
   └─ Runner/main.cpp             console host for the DLL
```

## What the core does

* **Grid** – `FGrid` is a width × height board with 4-directional movement. Every tile has an integer
  *weight* (extra movement cost, `-1` = impassable) and at most one occupying entity. It offers
  breadth-first paths, weighted (Dijkstra / A\*) paths and distances, reachable-area queries, Manhattan
  neighbourhoods, Bresenham line of sight and visible-tile sets.
* **Units** – `FBaseUnit` / `FUnit` carry combat stats (health, armor, aim, dodge), turn resources
  (action points, movement points), a weapon (damage, AP cost, range) and up to eight status effects.
* **Teams and turns** – `FTeamSystem` rotates `Player → Enemy → Neutral → Player…`. Only units of the
  current team may act; at the start of their team's turn their resources refresh and their status
  effects tick.
* **Battle controller** – `FBattleController` is the single entry point that game code (UI, AI) calls:
  spawn units, move, attack, heal, apply/remove statuses, perform an action, start a battle, end a turn.
  Every successful operation raises a callback (`OnUnitMoved`, `OnUnitDamaged`, `OnUnitDied`,
  `OnWinnerDeclared`, …) so presentation layers can stay decoupled from the rules.
* **Queries** – `FBattleQueries` is a read-only façade: movement area, attackable targets, visible
  units, line of sight, nearest enemy, paths, valid actions, winner.

See [architecture.md](architecture.md) for the class-by-class design, [extension-points.md](extension-points.md) for how a client plugs in weapons, actions and the attack hook, and
[gameplay-rules.md](gameplay-rules.md) for the exact rules the code enforces.

## Quick start

```powershell
cd BattlefieldCpp
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\bin\Release\BattlefieldTestRunner.exe
```

Using the library from your own code:

```cpp
#include "Core/BattleController.h"

FGrid grid(10, 10);
FBattleController controller(&grid);

FBaseUnit::FCombatStats stats{10, 10, 0, 10, 0};   // maxHealth, health, armor, aim, dodge
FBaseUnit::FTurnResources turn{5, 6};              // ap, move
FBaseUnit::FCombatWeapon rifle{5, 1, 5};           // damage, ap cost, range

FBaseUnit* soldier = controller.SpawnUnit(ETeams::Player, stats, turn, rifle, {1, 1});
FBaseUnit* raider  = controller.SpawnUnit(ETeams::Enemy,  stats, turn, rifle, {2, 1});

controller.OnUnitDied = [](const FBaseUnit* unit) { /* play animation */ };
controller.AttackUnitWithWeapon(soldier, raider);  // true when the attack was legal
controller.EndTurn();                              // Enemy team's turn now
```

Link against `Battlefield` (CMake target) – it brings the include path and the
`BATTLEFIELD_API` import macro with it. Further reading:

* [building.md](building.md) – requirements, configure/build/install, other compilers
* [testing.md](testing.md) – the test DLL, its C API, the runner, how to add tests
* [unreal-port-notes.md](unreal-port-notes.md) – what changed versus the Unreal module, and known quirks
