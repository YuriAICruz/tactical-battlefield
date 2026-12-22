# Project 3: GridTests.dll - the automation tests of Grid.dll, plus a tiny console host. Links Grid only (no
# Battlefield). Same layout and C API shape as BattlefieldTests; added from the root CMakeLists after enable_testing().

add_library(GridTests SHARED
  Private/Framework/TestExports.cpp
  Private/Tests/CoreTests.cpp
  Private/Tests/NeighbourTests.cpp
  Private/Tests/PathTests.cpp
  Private/Tests/SightTests.cpp
  Private/Tests/ShapeTests.cpp
  Private/Tests/UnitTests.cpp
  Private/Tests/MathTests.cpp
  Private/Tests/LogTests.cpp
  Private/Tests/HeightTests.cpp
  Private/Tests/TerrainEditTests.cpp
  Private/Tests/LandformTests.cpp
  Private/Tests/TerrainCodecTests.cpp
  Private/Tests/TerrainBenchmarkTests.cpp
)

target_include_directories(GridTests
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/Public
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_link_libraries(GridTests PUBLIC Grid)
target_compile_definitions(GridTests PRIVATE GRIDTESTS_EXPORTS)
set_property(TARGET GridTests PROPERTY FOLDER Tests)

# C4100: every test body keeps the `Parameters` argument of the automation API.
battlefield_set_warnings(GridTests
  MSVC_EXTRA /wd4100
  OTHER_EXTRA -Wno-unused-parameter)

# Console host: loads GridTests.dll and reports through the C API.
add_executable(GridTestRunner Runner/main.cpp)
target_link_libraries(GridTestRunner PRIVATE GridTests)
set_property(TARGET GridTestRunner PROPERTY FOLDER Tests)
battlefield_set_warnings(GridTestRunner)

add_test(NAME GridTests COMMAND GridTestRunner --quiet)
