# Testing

## What is tested

`BattlefieldTests.dll` contains the 166 automation tests of the Unreal module, transpiled from
`Source/Battlefield/Private/Tests` (the bodies are the originals; only the framework underneath changed), plus the
12 tests added for `features/finished/01-bugfixes.md`, 7 for `features/finished/02-unit-attributes.md`, 6 for `features/finished/03-tile-tags.md`, 10 for `features/finished/04-unit-turn-state.md`, 18 for `features/finished/05-weapon-definitions.md`, 11 for `features/finished/06-attack-resolve-hook.md` 13 for `features/finished/07-action-registry.md`, 10 for `features/09-text-mode.md`, 15 for `features/10-conversation-mode.md` 26 for `features/11-campaign.md` 19 for `features/12-battle-state-history.md` 9 for `features/13-line-of-fire.md` and 3 for `features/14-withdraw.md`, plus 8 for the Grid.dll split (339 in total): five grid tests for the position-record API (`RecordedPositionTest`, `RestoreUnitPositionTest`, `RestoreUnitPositionMovesTest`, `RestoreUnitPositionOccupiedTest`, `RemoveUnitFromTileKeepsRecordTest`), two history tests (`WithdrawnUnitKeepsRecordOnlyPositionTest`, `NonSquareGridRoundTripTest`) and one log test (`SinkIsSharedWithGridTest`), spread over the suites below. `GridStandaloneTests.exe` (`Grid/Tests/main.cpp`) is separate: 50 plain checks that link `Grid.dll` only, to prove it works without Battlefield (bounds, pathing around a wall, unit placement and team pass-through with exact distances, line of fire, recorded positions and the restore contract, grid↔world maths, the grid log sink).

| Suite (name prefix) | Source file | Tests | Covers |
|---|---|---|---|
| `Hellmarch.Battlefield.Actor.*` | `ActorTests.cpp` | 51 | units on the grid, movement/AP budgets, damage/heal/death, status effects and their events, attribute bag, tag and name, weapon list and range bands, client-defined status effects |
| `Hellmarch.Battlefield.Team.*` | `TeamTests.cpp` | 14 | turn rotation, who may act, refresh on turn start, defeat and winner |
| `Hellmarch.Battlefield.Grid.*` | `GridTests.cpp` | 67 | bounds, tiles, tile tags, grid↔world maths, neighbours, BFS and weighted paths, weighted distance/areas |
| `Hellmarch.Battlefield.Controller.*` | `BattlefieldControllerTests.cpp` | 59 | spawn (incl. name/attribute/weapon copy), move, attack (incl. range bands, resolve hook, preview, action registry), stray hit, reaction attack, end turn, death removal, victory |
| `Hellmarch.Battlefield.Query.*` | `BattlefieldQueryTests.cpp` | 35 | movement area, targets, attack area, available actions, visibility, line of sight, valid actions, winner |
| `Hellmarch.Battlefield.Text.*` | `TextSequenceTests.cpp` | 10 | text mode: page order and index, params copy, finish once, skip, rejected calls, queued calls from callbacks, reset and second run |
| `Hellmarch.Battlefield.Conversation.*` | `ConversationTests.cpp` | 15 | conversation mode: list order and explicit jumps, choices and recorded result, ending choice, rejected calls, `AddLine`/`Start` validation incl. graph check, skip, loops, queued calls from callbacks, reset |
| `Hellmarch.Battlefield.Campaign.*` | `CampaignTests.cpp` | 26 | campaign: the nine-node flow, defeat with and without `onDefeat`, `onVictory` branches, outcome rules per node kind, `AddNode`/`Start` validation, calls before `Start` and after the end, `GotoNode`, callback order and state, queued calls and `Reset` inside callbacks, attribute bag, `Save`/`Restore` round trips and corrupt snapshots, a real `FBattleController` skirmish driving a node |
| `Hellmarch.Battlefield.History.*` | `BattleHistoryTests.cpp` | 21 | battle state history: capture/restore round trip of every recorded field, canonical hash (same state same bytes, any change a new hash, client data excluded), `RewindTo`/`Truncate`/record cap and pool release, pool de-duplication, a 20-unit size budget, units spawned after a record removed and destroyed units recreated with their ids, dead units, status ticks, client status effects (kept, rebuilt by `OnRestoreStatusEffect`, refused without it), rejected restores that change nothing (bad index, grid size, inside callbacks), client blob, `OnStateRestored` as the only event, replay after a rewind reaching the same hash, turn determinism (the same record replayed 10 times from a Player and an Enemy phase, and in fresh controllers, gives the same result hash and the same event sequence; restores in any order land on their record and recapture to the same bytes) |
| `Hellmarch.Battlefield.Log.*` | `LogTests.cpp` | 1 | one log sink for both DLLs: `FBattlefieldLog::SetSink` reaches the grid's errors, `FGridLog::SetSink` changes what `FBattlefieldLog::GetSink` returns |
| `Hellmarch.Battlefield.Flow.*` | `BattlefieldFlowTests.cpp` | 27 | start battle, full turn cycles, an AI-vs-AI simulation, every controller event, unit wait state |

## Running

```powershell
build\bin\Debug\BattlefieldTestRunner.exe                       # everything
build\bin\Debug\BattlefieldTestRunner.exe --filter Grid.        # only tests whose name contains "Grid."
build\bin\Debug\BattlefieldTestRunner.exe --list                # print test names
build\bin\Debug\BattlefieldTestRunner.exe --quiet               # only failures + summary
build\bin\Debug\BattlefieldTestRunner.exe --verbose             # also print Battlefield's internal error log
build\bin\Debug\GridTestRunner.exe --quiet                      # GridTests.dll (same flags as above)
build\bin\Debug\GridStandaloneTests.exe                         # the Grid.dll-only checks
build\bin\Debug\DialogTestRunner.exe --quiet                    # DialogTests.dll (--filter, --list, --quiet)
ctest --test-dir build -C Debug --output-on-failure             # all four through CTest
```

The exit code is the number of failed tests (`0` = success, `2` = the filter matched nothing).

## The test DLL's C API

`BattlefieldTests/Public/BattlefieldTests.h` — a flat C interface so any host can drive the suite:

```c
int         BFT_GetTestCount(void);
const char* BFT_GetTestName(int index);
int         BFT_RunTests(const char* filter, BFT_ResultCallback cb, void* userData); // failed count, -1 = no match
void        BFT_SetVerboseLog(int enabled);
// void cb(const char* testName, int passed, int checks, const char* errors, void* userData)
```

Example from Python:

```python
import ctypes
dll = ctypes.CDLL(r"build\bin\Release\BattlefieldTests.dll")
CB = ctypes.CFUNCTYPE(None, ctypes.c_char_p, ctypes.c_int, ctypes.c_int, ctypes.c_char_p, ctypes.c_void_p)
failed = dll.BFT_RunTests(None, CB(lambda n, ok, c, e, u: print("PASS" if ok else "FAIL", n.decode())), None)
```

## The automation shim

`Private/Framework/AutomationShim.h` re-creates the small part of Unreal's automation API the tests use, so test code
reads exactly as it did in the engine:

| Unreal API | Shim |
|---|---|
| `IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "Name", Flags)` | declares `Class : FAutomationTestBase` and self-registers it in `FTestRegistry` |
| `bool Class::RunTest(const FString& Parameters)` | unchanged |
| `TestTrue/False/Equal/NotEqual/GreaterThan/Null/NotNull` | same signatures; failures are collected, the test continues |
| `FString`, `TEXT("…")` | `std::string`, identity macro |
| `EAutomationTestFlags::…` | accepted and ignored |

A test fails if any check failed, if `RunTest` returned `false`, or if it threw. Tests are executed in alphabetical
order of their full name.

## Adding a test

1. Open (or create) a `*.cpp` in `BattlefieldTests/Private/Tests/` and include `Framework/AutomationShim.h`
   and `Tests/TestsHelper.h`.
2. Declare and implement:

   ```cpp
   IMPLEMENT_SIMPLE_AUTOMATION_TEST(MyNewTest, "Hellmarch.Battlefield.Grid.MyNewTest",
       EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

   bool MyNewTest::RunTest(const FString& Parameters)
   {
       FGrid grid = TestsHelper::CreateTestGrid();
       TestTrue(TEXT("Origin is valid"), grid.IsValid(0, 0));
       return true;
   }
   ```
3. If it is a new file, add it to `BattlefieldTests/CMakeLists.txt`.

`TestsHelper` provides the base stats/resources/weapon constants, `CreateTestGrid(w, h)` (default 10 × 10),
`CreateController(&grid)` and `ContainsTile(list, coord)`.

## MovementTests.dll (Movement.dll)

`MovementTests/` tests `Movement.dll`, with the same layout and runner flags as `GridTests` (it reuses its
`AutomationShim.h`): 98 tests for walking, facing, events, timing, input, locks and scripts, interaction, pushing and
save/load.

```powershell
build\bin\Debug\MovementTestRunner.exe --quiet
```

## DialogTests.dll (Dialog.dll on its own)

`DialogTests/` is a test DLL with the same layout, linking `Dialog.dll` only. The C API is in
`DialogTests/Public/DialogTests.h` with a `DT_` prefix (`DT_GetTestCount`, `DT_GetTestName`, `DT_RunTests`; there is no
log to switch on), and `DialogTestRunner.exe` is its console host. See [dialog.md](dialog.md).

## GridTests.dll (Grid.dll on its own)

`GridTests/` is a second test DLL with the same layout as `BattlefieldTests`, but it links `Grid.dll` only. Its shim
(`Private/Framework/AutomationShim.h`) is a copy of the one above that includes `Platform/GridTypes.h` instead of
Battlefield's `CoreTypes.h`. The C API is the same with a `GT_` prefix (`GT_GetTestCount`, `GT_GetTestName`,
`GT_RunTests`, `GT_SetVerboseLog`, which routes `FGridLog` to stderr), and `GridTestRunner.exe` takes the same flags
and exit codes as `BattlefieldTestRunner.exe`. The 67 grid tests in `BattlefieldTests/…/GridTests.cpp` stay where they
are; GridTests adds new cases, it does not repeat them.

| Suite (name prefix `Hellmarch.Grid.`) | Source file | Tests | Covers |
|---|---|---|---|
| `Construction.*`, `Bounds.*`, `Coordinate.*`, `TileData.*`, `Distance.*` | `CoreTests.cpp` | 18 | empty, 1×1 and non-square grids, default tiles, copies, edges, row-major index, coordinate operators, weight/tag/sight setters, Manhattan distance incl. a 65535-wide grid |
| `Neighbours.*`, `WeightedNeighbours.*` | `NeighbourTests.cpp` | 12 | diamond counts `2s(s+1)`, edges and corners, output cleared, ally pass-through, enemies block, unchecked search, start on own unit |
| `Path.*`, `WeightedPath.*`, `WeightedDistance.*`, `SearchReuse.*` | `PathTests.cpp` | 15 | 4-connected shortest paths, exact step and cost budgets, units and weights, path cost == weighted distance, `-1` cases, 1000 mixed searches give stable results |
| `LineOfSight.*`, `VisibleTiles.*`, `LineOfFire.*`, `FiringTiles.*`, `FindShot.*`, `TilesOnLine.*` | `SightTests.cpp` | 31 | walls, units and end tiles, range-0 / diamond / clipped visibility, shadows, line-of-fire symmetry on 20 random maps, lean-out tiles, range bands, the tiles a shot passes through (`features/35-occlusion-and-stray-hit.md`) |
| `Units.*`, `Record.*`, `Teams.*` | `UnitTests.cpp` | 13 | move refusals (null, outside, wall, occupied, `CanMove` false), old tile released, unknown position, team masks, `ClearUnits` keeps terrain, record-only restore, `HasFlag`/`Invert`, `FGridEntity` defaults |
| `Math.*` | `MathTests.cpp` | 5 | other and fractional tile sizes, negative coordinates, centred round trip with an offset, overloads |
| `Log.*` | `LogTests.cpp` | 5 | set/get sink, printf formatting and verbosity, silent null sink, 512-byte truncation, grid errors reach the sink |

New tests use `GRID_TEST(Suite, Name) { … return true; }` from `Private/Tests/GridTestsHelper.h`, which also provides
`CreateGrid`, `MakeWall`, `Contains`, `HasDuplicates`, `IsContinuousPath`, `PathCost`, `MakeEntity`, `FFrozenEntity`
(`CanMove` false) and `FLogCapture` (captures `FGridLog` and puts the previous sink back).

**Bug found by this suite:** `Distance.LargeGridDoesNotWrap` caught `FGrid::GetDistance` returning its result through
the `uint16` search heuristic, so on a 65535 × 3 grid the corner-to-corner distance 65536 came back as 0. It now sums
the two axes in `int32`.

## Spatial tests

`Hellmarch.Spatial.*` (`Spatial*Tests.cpp` in `BattlefieldTests`) cover `FBattlefield` and the new grid geometry.
Each name starts with the requirement id of [feature 37](features/37-battlefield-spatial-roadmap.md).
