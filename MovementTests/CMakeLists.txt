# MovementTests.dll and its console runner: the automation tests of Movement.dll. Same shape as GridTests; reuses its
# AutomationShim.h.

add_library(MovementTests SHARED
  Private/Framework/TestExports.cpp
  Private/Tests/WalkTests.cpp
  Private/Tests/FacingTests.cpp
  Private/Tests/EventTests.cpp
  Private/Tests/TimingTests.cpp
  Private/Tests/LifecycleTests.cpp
  Private/Tests/InputTests.cpp
  Private/Tests/LockTests.cpp
  Private/Tests/InteractionTests.cpp
  Private/Tests/PushTests.cpp
  Private/Tests/AdvancedPushTests.cpp
  Private/Tests/SnapshotTests.cpp
  Private/Tests/AnswerTests.cpp
)

target_include_directories(MovementTests
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/Public
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private ${PROJECT_SOURCE_DIR}/GridTests/Private)

target_link_libraries(MovementTests PUBLIC Movement)
target_compile_definitions(MovementTests PRIVATE MOVEMENTTESTS_EXPORTS)
set_property(TARGET MovementTests PROPERTY FOLDER Tests)

# C4100: every test body keeps the `Parameters` argument of the automation API.
battlefield_set_warnings(MovementTests
  MSVC_EXTRA /wd4100
  OTHER_EXTRA -Wno-unused-parameter)

add_executable(MovementTestRunner Runner/main.cpp)
target_link_libraries(MovementTestRunner PRIVATE MovementTests)
set_property(TARGET MovementTestRunner PROPERTY FOLDER Tests)
battlefield_set_warnings(MovementTestRunner)

add_test(NAME MovementTests COMMAND MovementTestRunner --quiet)
