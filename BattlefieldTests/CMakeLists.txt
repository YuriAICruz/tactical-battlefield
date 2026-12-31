# Project 2: BattlefieldTests.dll - the transpiled automation tests, plus a tiny console host.

add_library(BattlefieldTests SHARED
  Private/Framework/TestExports.cpp
  Private/Tests/ActorTests.cpp
  Private/Tests/BattlefieldControllerTests.cpp
  Private/Tests/BattleHistoryTests.cpp
  Private/Tests/BattlefieldFlowTests.cpp
  Private/Tests/BattlefieldQueryTests.cpp
  Private/Tests/CampaignTests.cpp
  Private/Tests/EconomyControlTests.cpp
  Private/Tests/EconomyLoanTests.cpp
  Private/Tests/EconomyMarketTests.cpp
  Private/Tests/EconomyRecordTests.cpp
  Private/Tests/EconomyResourceTests.cpp
  Private/Tests/EconomyStorageTests.cpp
  Private/Tests/EconomyTransactionTests.cpp
  Private/Tests/EconomyWorldTests.cpp
  Private/Tests/GridTests.cpp
  Private/Tests/LogTests.cpp
  Private/Tests/TeamTests.cpp
  Private/Tests/TextSequenceTests.cpp
  Private/Tests/SpatialCoreTests.cpp
  Private/Tests/SpatialZoneTests.cpp
  Private/Tests/SpatialElevationTests.cpp
  Private/Tests/SpatialObjectTests.cpp
  Private/Tests/SpatialCoverTests.cpp
  Private/Tests/SpatialLayerTests.cpp
  Private/Tests/SpatialMovementTests.cpp
  Private/Tests/SpatialTerrainEditTests.cpp
  Private/Tests/SpatialStructureTests.cpp
  Private/Tests/SpatialBuildingTests.cpp
  Private/Tests/SpatialCodecTests.cpp
  Private/Tests/SpatialBenchmarkTests.cpp
  Private/Tests/SpatialReviewTests.cpp
)

target_include_directories(BattlefieldTests
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/Public
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

find_package(Threads REQUIRED) # the economy's concurrency test
target_link_libraries(BattlefieldTests PUBLIC Battlefield PRIVATE Economy Threads::Threads)
target_compile_definitions(BattlefieldTests PRIVATE BATTLEFIELDTESTS_EXPORTS)

# C4100/C4189: the transpiled tests keep the original `Parameters` argument and a few unused locals.
battlefield_set_warnings(BattlefieldTests
  MSVC_EXTRA /wd4100 /wd4189
  OTHER_EXTRA -Wno-unused-parameter -Wno-unused-variable)

# Console host: loads BattlefieldTests.dll and reports through the C API.
add_executable(BattlefieldTestRunner Runner/main.cpp)
target_link_libraries(BattlefieldTestRunner PRIVATE BattlefieldTests)

add_test(NAME BattlefieldTests COMMAND BattlefieldTestRunner --quiet)
