# Building

## Requirements

* CMake ≥ 3.20
* A C++20 compiler: MSVC 2022 (v143, tested with 14.44), or a recent GCC/Clang for the Linux/macOS shared-library build.
* Nothing else — no Unreal Engine, no third-party libraries.

## Configure and build (Windows, Visual Studio 2022 / Build Tools)

```powershell
cd BattlefieldCpp
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
cmake --build build --config Release
```

Outputs land in `build\bin\<Config>\`:

| File | Project |
|---|---|
| `Grid.dll` (+ `.pdb`, import lib in `build\lib`) | Grid |
| `GridStandaloneTests.exe` | Grid (tests that link Grid only) |
| `Battlefield.dll` (+ `.pdb`, import lib in `build\lib`) | Battlefield |
| `BattlefieldTests.dll` | BattlefieldTests |
| `BattlefieldTestRunner.exe` | BattlefieldTests (console host) |
| `Dialog.dll` (+ `.pdb`, import lib in `build\lib`) | Dialog (see [dialog.md](dialog.md); installs as `lib\cmake\Dialog`) |
| `DialogTests.dll` | DialogTests (links Dialog only) |
| `DialogTestRunner.exe` | DialogTests (console host) |
| `Movement.dll` (+ `.pdb`, import lib in `build\lib`) | Movement |
| `MovementTests.dll`, `MovementTestRunner.exe` | MovementTests |
| `Economy.dll` (+ `.pdb`, import lib in `build\lib`) | Economy (see [economy.md](economy.md)) |

All of them are written to the same folder so Windows resolves the DLLs without any `PATH` changes. Debug builds add the
`d` postfix (`Gridd.dll`, `Battlefieldd.dll`).

Other generators work too, for example Ninja from a *Developer PowerShell for VS*:

```powershell
cmake -S . -B build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja
```

`Generate.bat run` / `./Generate.sh <Config> run` runs the Battlefield suite and then `GridStandaloneTests`. The compiler
warnings of all projects come from one function, `battlefield_set_warnings`, in `cmake/Warnings.cmake`.

## Visual Studio / Rider solution

Run `Generate.bat` (or `cmake -S . -B vs2022 -G "Visual Studio 17 2022" -A x64`) to produce
`vs2022\BattlefieldCpp.sln` (`Generate.bat -h` / `./Generate.sh -h` print the usage), then open it in Visual Studio 2022 or Rider (File → Open → the `.sln`).
It contains the five libraries and their test projects; `BattlefieldTestRunner` is the startup project, so
**F5 debugs the whole suite** and breakpoints in `Battlefield/Private` are hit. To debug a single test, set
*Debugging → Command Arguments* of `BattlefieldTestRunner` to `--filter Grid.NeighbourTest`.

The solution is generated, not hand-maintained: after adding or removing source files edit the `CMakeLists.txt`
and the IDE reloads the solution (or re-run the script). `vs2022/` is git-ignored.
Rider can also open the root `CMakeLists.txt` directly as a CMake project.

## Options

| Option | Default | Effect |
|---|---|---|
| `BATTLEFIELD_BUILD_TESTS` | `ON` | Build `BattlefieldTests.dll`, the runner, `GridStandaloneTests` and the CTest entries. Turn off to ship only the libraries. |

Compile definitions:

| Definition | Where | Meaning |
|---|---|---|
| `BATTLEFIELD_EXPORTS` | set by CMake while building `Battlefield.dll` | `BATTLEFIELD_API` → `dllexport` |
| `BATTLEFIELD_STATIC` | set by you | `BATTLEFIELD_API` → empty; compile the `Battlefield/Private` sources directly into your own binary. Grid is separate: without `GRID_STATIC` it is still `Grid.dll` |
| `GRID_EXPORTS` | set by CMake while building `Grid.dll` | `GRID_API` → `dllexport` |
| `GRID_STATIC` | set by you | `GRID_API` → empty; compile the `Grid/Private` sources directly into your own binary. Neither static define is used by this repo's CMake |

## Install / consume from another project

```powershell
Generate.bat install Debug        # builds and installs into BattlefieldCpp\dist
Generate.bat install Release      # installing both configurations into the same prefix is supported
```

`dist\` then contains `bin\Battlefield.dll` and `bin\Grid.dll`, their import libs in `lib\`, the Battlefield headers in
`include\`, the Grid headers in `include\Grid\`, and two CMake packages: `lib\cmake\Battlefield` and `lib\cmake\Grid`.
`Movement`, `Dialog` and `Economy` install next to them, each with its own package in `lib\cmake`.
`find_package(Battlefield)` finds the Grid package by itself (it looks in `lib\cmake\Grid` next to its own; set
`Grid_DIR` to override). On Linux and macOS both libraries get `INSTALL_RPATH` `$ORIGIN` (`@loader_path`), so the
installed `libBattlefield` finds `libGrid` next to itself. A consumer lives in its **own** project and solution (see
`../BattlefieldGame`, documented in its own `docs/`):

```cmake
find_package(Battlefield CONFIG REQUIRED)          # with -DBattlefield_DIR=<dist>/lib/cmake/Battlefield
target_link_libraries(MyGame PRIVATE Battlefield::Battlefield)   # include path + dllimport come along
```

Copy the DLLs of the configuration you build (`Battlefield.dll` and `Grid.dll`, or `Battlefieldd.dll` and `Gridd.dll` for Debug) next to your executable; the sample does this in a post-build step with `$<TARGET_FILE:Battlefield::Battlefield>` and `$<TARGET_FILE:Grid::Grid>`. A project that only needs the grid can use `find_package(Grid CONFIG REQUIRED)` and link `Grid::Grid`. Free walking comes from a third package in the same `dist`: `find_package(Movement CONFIG REQUIRED)`, link `Movement::Movement`, and copy `Movement.dll` (`Movementd.dll`) next to the executable as well. `Dialog` and `Economy` work the same way (`Dialog::Dialog`, `Economy::Economy`). Debug carries a `d` postfix (`DEBUG_POSTFIX`) precisely so both configurations can live in one `dist`: without it the second install overwrote the first.

## ABI notes

The exported API uses C++ types in its signatures (`std::vector`, `std::function`, `std::unique_ptr` members).
Build the DLL and every client with the **same compiler version and the same dynamic C runtime** (`/MD` or `/MDd`;
CMake's default). Mixing Debug and Release binaries is not supported.
