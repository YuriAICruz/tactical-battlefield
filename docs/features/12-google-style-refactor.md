# 12 Refactor to the Google C++ Style Guide (DLL repo)

Status: **design, not implemented**. All tasks below are open. Companion: `BattlefieldGame/docs/features/18-google-style-refactor.md` (game repo). Written for AI agents: every phase has a goal, a file list, an objective check and a stop condition.

Target: <https://google.github.io/styleguide/cppguide.html>. Goal: code that passes `clang-format` (Google) and `clang-tidy` (Google naming) with **zero behaviour change**.

## Read first (in this order)

| File | Use |
|---|---|
| [style/google-cpp-rules.md](../style/google-cpp-rules.md) | 150 rule IDs (HDR, SCP, CLS, FUN, OTH, NAM, CMT, FMT...) with grep checks and fixes. Cite these IDs in commits. Model-summarised: re-check wording against the guide when in doubt. |
| [style/audit-dll.md](../style/audit-dll.md) | Per-file measured violations for `Battlefield/Public`, `Battlefield/Private`, `BattlefieldTests`, build config. |
| [style/cross-repo-impact.md](../style/cross-repo-impact.md) | Which renames leak into the game repo, Lua, recordings, exports. Decides phase order. |
| [unreal-port-notes.md](../unreal-port-notes.md) | Why `F`/`E` prefixes exist. |

## Scope and size (measured 2026-11-30)

| Area | Files | Lines | Notes |
|---|---|---|---|
| `Battlefield/Public` | 26 headers | 1154 | exported API, `#pragma once`, tabs, Allman |
| `Battlefield/Private` | 12 `.cpp` | 2596 | 183 functions, 11 over 40 lines |
| `BattlefieldTests` | 11 files | ~5700 | 243 tests, custom Unreal-like shim |
| Lines over 80 cols | | | public 111, private 101, tests 412 |
| Tab-indented lines | | | public 679, private 1589, tests 3217 |
| Line endings | | | CRLF everywhere; `GridEntity.cpp` lacks final newline |
| Tooling | | | no `.clang-format`, `.clang-tidy`, `.editorconfig`, no `-Werror`, no sanitizers |

## Deviation ledger (decide once, then enforce in tooling)

Mark each as **exempt** (kept on purpose, documented, ignored by clang-tidy) or **convert**. Defaults below.

| ID | Rule (Google) | Current | Default | Why |
|---|---|---|---|---|
| D1 | NAM: type/enum names `PascalCase` without `F`/`E`/`I` prefix | 54 `F/E/I` types, 635 uses in the DLL, see cross-repo-impact.md for game counts | **exempt** | Twin of the Unreal module; parity names (see unreal-port-notes). Revisit only if the Unreal twin is dropped. |
| D2 | NAM: data members `snake_case_`, bools without `b` | `mFoo`, `bFoo` (46 + 154 lines) | **convert in private classes, exempt in public structs that mirror Unreal** | Private members are source-only. Public fields are brace-initialised aggregates: reordering/renaming breaks users. |
| D3 | HDR-05 guard `#define BATTLEFIELD_CORE_GRID_H_` | `#pragma once` (26/26) | **convert** | Mechanical, safe. Guard = `BATTLEFIELD_<PATH FROM Public/>_H_`. |
| D4 | file extension `.cc` | `.cpp` | **exempt** | Guide allows project choice; renaming churns CMake for nothing. |
| D5 | NAM file names `lowercase_snake` | PascalCase (`BattleController.h`) | **convert last (phase 7), optional** | Include paths are public API; atomic across repos. |
| D6 | SCP namespaces | none; ~50 global types, `int32` aliases global | **convert in phase 6** | Breaking, atomic with the game repo. Unreal `FVector`/`FMath` name clash risk. |
| D7 | FMT 2 spaces, 80 cols, attached braces | tabs (4 wide), Allman | **convert** (strict Google) | One `clang-format` pass. Open decision O1. |
| D8 | FUN non-const ref outputs, outputs last | 25 in public, 22 in private | **convert** (pointer outputs or return values) | Signature change: atomic with the game repo. |
| D9 | OTH exceptions banned | not used in DLL | n/a | Lua exemption lives in the game repo. |
| D10 | exported STL in signatures | everywhere | **exempt** | Same compiler and CRT contract (`building.md`). |

Open decisions for the user (defaults in bold):
- **O1** strict Google layout (2 spaces, 80 cols) vs relaxed (4 spaces, 120 cols, tabs->spaces). Default: strict. The audits propose a relaxed `.clang-format`; use it only if the user asks.
- **O2** whether D5 (file renames) is wanted at all.
- **O3** whether public types get a `battlefield` namespace (D6).

## Hard constraints for the refactoring agent

1. **No behaviour change.** Do not fix gameplay quirks (see `gameplay-rules.md` section 10). Style only. Real defects found by the audits are listed below and go in separate `cpp` commits.
2. **Order matters.** Do phases in order. Each phase ends with a green full test run before the next starts.
3. **ABI.** Do not reorder members or virtuals of exported classes, and do not rename exported classes/methods outside phases 5-7 (no `.def` file: exports are decorated from the headers).
4. **Stable names that must not change:** `BFT_*` C API (`BattlefieldTests.h`), test names (built from `#ClassName` in `AutomationShim.h:210`, used by `--list` and `BFT_RunTests` filters), `BATTLEFIELD_API`, macros `BF_LOG`, `ETeams` string mapping used by Lua in the game repo.
5. **Do not commit mixed types** (CLAUDE.md): `cmake` (tooling files), `cpp` (library sources), `test` (BattlefieldTests), docs with the commit they describe.
6. Reformatting commits are huge; keep them **format-only** and separate from logic, so `git diff -w --stat` and `git blame --ignore-rev` stay useful. Record the format-only commit hashes in `.git-blame-ignore-revs`.

## Phases

```plantuml
@startuml
title Refactor phases (DLL repo)
start
:P0 Baseline and tooling\n(cmake: .clang-format, .clang-tidy, lint targets);
:P1 Mechanical, zero-risk\n(guards, includes, whitespace, dead code);
:P2 Types and casts\n(explicit, nullptr, sized ints, const_cast, init);
:P3 Test suite hygiene\n(silent passes, fixtures, BFT_TEST macro);
:P4 Function shape\n(split long functions, lambdas, constants);
:P5 Format-only pass\n(clang-format Google);
:P6 Public API changes\n(output params, namespace, access, copy rules)\n**atomic with game repo**;
:P7 Naming + file renames\n(optional, atomic with game repo);
stop
note right
  After every phase:
  full build, 0 new warnings,
  --list diff, 243 pass,
  game repo ctest (19 entries)
end note
@enduml
```

### P0 Baseline and tooling (`cmake` commit)
- Record baseline: `BattlefieldTestRunner.exe --list > baseline-tests.txt` (243 names) and a `--quiet` run (`243 tests, 243 passed`, capture the check count N, not yet recorded). Run via `Generate.bat run Debug`.
- Add `.clang-format` (`BasedOnStyle: Google`, plus justified overrides only), `.clang-tidy` (Google checks + `readability-identifier-naming` with ignore regexes for `F*`, `E*`, `BFT_*`, macros, enumerators), `.editorconfig` (LF vs CRLF decision: choose LF, add `.gitattributes`). Drafts are in `style/audit-dll.md` section D and `style/cross-repo-impact.md` section 5; the rule digest ends with a composite config. Verify option names against the installed version.
- Add CMake option `BATTLEFIELD_ENABLE_LINT` with `format`, `format-check` and `tidy` targets (opt-in, default off).
- `clang-format`/`clang-tidy` 19.1.5 exist in VS BuildTools (`...\VC\Tools\Llvm\x64\bin`, not on PATH). cpplint and g++/clang++ are not installed. Do not assume PATH.
- Fix doc mismatch: `testing.md` uses `build\`, `Generate.bat` uses `vs2022\`, `Generate.sh` uses `build-<config>\`.
- Done when: baseline files exist, lint targets run on one file without errors.

### P1 Mechanical (`cpp` commits, one per folder)
Targets, by rule ID (checks in `google-cpp-rules.md`):
- HDR-05 replace `#pragma once` with `#ifndef BATTLEFIELD_<PATH>_H_` guards (26 headers).
- HDR include order: related header, C system, C++ std, other libs, project. Wrong in `BattlefieldController.cpp:2`, `Grid.cpp:2-7`, std-after-project in `BaseUnit.h`, `Grid.h`, `Troupe.h`.
- IWYU: add direct includes (`<algorithm>`, `<cstdlib>`, `<cstdint>`...) in 6 private files and 9 headers; drop unneeded ones in `BattlefieldData.h`, `TeamSystem.h`; unify 12 relative includes to root-relative.
- Whitespace: trailing whitespace (7 lines in 4 public headers), missing final newline `GridEntity.cpp`, `//Name` comments without space (`BattleController.h:33,37,40`).
- Dead code: `ContainsTile` (`BattleQueries.cpp:7`, unused), commented-out code `Grid.cpp:178`, `CreateTestEnemies` (`BattleQueryTests.cpp:7`).
- Internal linkage: `GetNextTeam` (`TeamSystem.cpp:3`) into an anonymous namespace or `static`.
- Done when: build has zero new warnings, tests identical.

### P2 Types, casts, init (`cpp`)
- `explicit` on 6 single-arg ctors: `BattlefieldData.h:10`, `GridEntity.h:12`, `BaseStatusEffect.h:9`, `BaseUnit.h:72`, `Troupe.h:15`, `BattleController.h:64`. (Source-compatible unless callers rely on implicit conversion: compile the game repo.)
- Initialise `FTeamSystem::mCurrentTeam`, `mCurrentTeamsUnitsCount` (`TeamSystem.h:25-26`), verify in the `.cpp` first.
- Declare copy/move on `FBattleController` (`BattleController.h:13`): `= delete` (documented non-copyable, holds internal pointers).
- Constants: `MAX_EFFECTS_PER_UNIT`, `AllTeams`, `AllAction` -> `kName` (constexpr); `Core/Action.h:26 kDefaultActionId` is a namespace-scope `std::string` (dynamic init): make it `constexpr std::string_view` or a function. Local `constexpr Teams` (`BattleQueries.cpp:39`) -> `kTeams`.
- `const_cast` at `Grid.cpp:655,709`, `TeamSystem.cpp:68`, `BattleQueries.cpp:254`: remove by adding const overloads or fix constness.
- Integer: `Grid.cpp:131` int->size_t, `Grid.cpp:278` overflow in `reserve`, `BaseUnit.cpp:65-67` implicit float->int (use `static_cast`, keep value identical: check rounding vs truncation).
- Magic numbers: `-1` sentinel (13 lines), log buffer 512, `INT16_MAX`/`INT32_MAX` sentinels -> named `kConstants` in an anonymous namespace.
- Remove default `[&]` captures: 8 in `Grid.cpp:338-623`, `BattleController.cpp:383,405`; list captures explicitly.
- Param names: `MoveUnit(Unit, Destination)` (`BattleController.h:74`), `operator` params `Other` (`Grid.h:23-52`), `AttackUnitRaw` calls its attacker `healer` (`BattleController.h:80`): parameter renames are source-safe.
- Declaration order inside classes: types, constants, ctors, dtor, methods, then data (`BaseUnit.h:64-72`, `BattleController.h:34-64`, `Grid.h:145-157`). **Do not move data members of exported classes without checking `sizeof` and aggregate init** (see constraint 3). Methods may move freely.
- Done when: build clean, tests identical, game repo still builds against reinstalled `dist`.

### P3 Test suite hygiene (`test` commits)
- Silent passes on failed precondition: `ActorTests.cpp:745`, `BattlefieldControllerTests.cpp:704,791`, `BattlefieldQueryTests.cpp:717` (an early `return` counts as pass). Make them `TestTrue(...)` failures first, run, and if they now fail, report to the user: they are **real defects found**, not style.
- Signed/unsigned compare `BattlefieldFlowTests.cpp:255`; unused locals `ActorTests.cpp:484,495,523`; remove the warning suppressions (`-Wno-unused-parameter`, `/wd4100`) after naming unused params with comments (`/*params*/`).
- `ToDisplayString` prints `const char*` as an address (`AutomationShim.h`): print the string.
- Macros in `AutomationShim.h` -> inline functions/templates where possible. Optionally add `BFT_TEST(Suite, Name)` that keeps the same final names (test names must not change).
- Fixture struct to remove duplication (86 controller+grid setups, 169 `CreateTestGrid` calls, 58 `SpawnUnit`).
- `TestsHelper` is a static-only class: use a namespace of functions.
- 10 tests lack a `Test` suffix: **do not rename** (names are public); document instead.
- `AIVsAISimulationTest` (89 lines, `BattlefieldFlowTests.cpp:189`): split helpers.
- Done when: `--list` diff is empty, N checks >= baseline.

### P4 Function shape (`cpp`)
Split or simplify, keeping private helpers in an anonymous namespace:
`RunWeightedSearch` (100 lines), `GetPath` (92), `SpawnUnit` (81, 8 params: introduce a params struct internally only), `HasLineOfSight` (66, nesting 5). Remaining functions over 40: see `style/audit-dll.md`. One function per commit, tests after each.

### P5 Format-only pass (`cpp` and `test`, separate commits)
Run clang-format on `Battlefield/Public`, then `Private`, then tests. Convert CRLF -> LF only if `.gitattributes` is added in P0. Record commits in `.git-blame-ignore-revs`. Verification: tokens identical. Diff with `git diff -w --ignore-blank-lines` must show only whitespace/brace moves; run the full suite; compare `dumpbin /exports Battlefield.dll` before/after: **export list must be identical**.

### P6 Public API changes (atomic with game repo)
Coordinate with `BattlefieldGame` feature 18. Use a deprecated alias header for one release where possible (`using OldName = NewName;` works for types, not for `enum class` enumerators).
- Output parameters: 25 public non-const `&` outputs (14 in `BattleQueries.h`; output in the middle at `Grid.h:96,100,106,109,113`): outputs last, as pointers or return values.
- Public mutable data: 19 `std::function` callbacks in `FBattleController`, 6 in `FBaseUnit` (inherited, **exempt** under D1/Unreal parity), 16 event fields in 5 `class`es -> `struct`.
- Optional: namespace (D6).
- After the DLL change: `Generate.bat install Debug`, then run the game repo suite (19 ctest entries).

### P7 Naming and file renames (optional, atomic)
Only with user approval of O2. `git mv` with include fixes in both repos; keep forwarding headers for one release.

## Verification recipe (run after every phase)

```powershell
# in E:\Projects\cpp\BattlefieldCpp
.\Generate.bat run Debug                       # build + run 243 tests
.\vs2022\bin\Debug\BattlefieldTestRunner.exe --list | Out-File list-now.txt
Compare-Object (Get-Content baseline-tests.txt) (Get-Content list-now.txt)   # must be empty
.\Generate.bat install Debug                   # refresh dist/ for the game repo
# then in E:\Projects\cpp\BattlefieldGame
.\Generate.bat test Debug                      # 19 ctest entries, expects "100% tests passed"
```

Pass line: `243 tests, 243 passed, 0 failed`, exit code 0, no new compiler warnings in `Battlefield/` or `BattlefieldTests/`.

## Per-phase measurable targets

| Metric | Command | Now | After P5 |
|---|---|---|---|
| lines > 80 cols | `rg -c '.{81,}' Battlefield BattlefieldTests -g '*.{h,cpp}'` | public 111, private 101, tests 412 | 0 |
| tab-indented lines | `rg -c '^\t' ...` | 5485 | 0 |
| `#pragma once` | `rg -l '#pragma once' Battlefield` | 26 | 0 (P1) |
| functions > 40 lines | audit tooling | 11 private, 1 test | 0 (P4) |
| `const_cast` | `rg -c const_cast` | 4 | 0 (P2) |
| default `[&]` captures | `rg -c '\[&\]'` | 8 | 0 (P2) |
| public non-const `&` outputs | manual | 25 | 0 (P6) |
| clang-tidy naming warnings (non-exempt) | `tidy` target | n/a | 0 |

## Tests required for this feature

Per CLAUDE.md every change needs tests. This feature adds no behaviour, so tests are the **existing 243** plus:
- A test (P2) that `FBattleController` is not copyable (`static_assert(!std::is_copy_constructible_v<FBattleController>)`).
- A test (P2) that default-constructed `FTeamSystem` has defined `mCurrentTeam` values.
- Tests for the silent-pass fixes (P3): each must fail when the precondition is broken (temporarily revert to show failing-then-passing).
- A `test` that checks the exported-symbol list is unchanged (script comparing `dumpbin /exports` output with a stored list), added in P0.

## Risks

| Risk | Mitigation |
|---|---|
| Format pass hides a real change | Format-only commits, whitespace-insensitive diff, tests |
| Renaming exported symbol breaks link in game repo | Exports diff, reinstall `dist/`, game ctest |
| Test names change and filters break | `--list` diff against baseline |
| `.bfrec` recordings invalidated | The recording header hashes all `scripts/**/*.lua`: never touch Lua in this feature; see game doc |
| Behaviour change by cast cleanup (float->int) | Keep truncation semantics, add a test before changing |
| Style tooling not installed | Use VS BuildTools LLVM path; do not add CI that requires it before P0 |

## Commit plan (CLAUDE.md: one commit per type, confirm first)

`cmake` (P0 tooling), `cpp` (P1, P2, P4, P5 library), `test` (P3, P5 tests), docs with each commit. This documentation-only branch holds `docs/features/12-*`, `docs/style/*` and README updates.
