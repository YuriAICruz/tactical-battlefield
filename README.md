# BattlefieldCpp

Pure C++20 port of the Hellmarch `Battlefield` module (turn-based grid tactics core) as CMake projects that build to
DLLs: **`Grid`** (the tile grid: pathing, line of sight and fire, unit placement; no dependencies), **`Battlefield`**
(the game core, links `Grid`), **`BattlefieldTests`** (the transpiled tests) and **`GridTests`** (the tests of `Grid`
alone, linking `Grid` only). `Grid` also has its own small check program, `GridStandaloneTests`. **`Dialog`** (see
[`docs/dialog.md`](docs/dialog.md)) runs conversations and depends on nothing; its tests are `DialogTestRunner`.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\bin\Release\BattlefieldTestRunner.exe
build\bin\Release\GridTestRunner.exe
build\bin\Release\GridStandaloneTests.exe
```

`Generate.bat install <Config>` installs both DLLs and both CMake packages (`Battlefield`, `Grid`) into `dist\`. A client
needs `Battlefield.dll` and `Grid.dll` next to its executable; `find_package(Battlefield)` finds the Grid package by itself.

Full documentation is in [`docs/`](docs/README.md).
