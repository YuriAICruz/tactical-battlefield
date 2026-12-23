# DialogTests.dll - the automation tests of Dialog.dll, plus a tiny console host. Links Dialog only. Same layout and
# C API shape as GridTests; added from the root CMakeLists after enable_testing().

add_library(DialogTests SHARED
  Private/Framework/TestExports.cpp
  Private/Tests/ChoiceTests.cpp
  Private/Tests/ActionTests.cpp
  Private/Tests/ConditionTests.cpp
  Private/Tests/EventTests.cpp
  Private/Tests/VariableTests.cpp
  Private/Tests/InputTests.cpp
  Private/Tests/LifecycleTests.cpp
  Private/Tests/SaveTests.cpp
  Private/Tests/SessionTests.cpp
  Private/Tests/SpeakerTests.cpp
  Private/Tests/TextTests.cpp
  Private/Tests/ViewTests.cpp
  Private/Tests/ValidationTests.cpp
)

target_include_directories(DialogTests
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/Public
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_link_libraries(DialogTests PUBLIC Dialog)
target_compile_definitions(DialogTests PRIVATE DIALOGTESTS_EXPORTS)
set_property(TARGET DialogTests PROPERTY FOLDER Tests)

# C4100: every test body keeps the `Parameters` argument of the automation API.
battlefield_set_warnings(DialogTests
  MSVC_EXTRA /wd4100
  OTHER_EXTRA -Wno-unused-parameter)

# Console host: loads DialogTests.dll and reports through the C API.
add_executable(DialogTestRunner Runner/main.cpp)
target_link_libraries(DialogTestRunner PRIVATE DialogTests)
set_property(TARGET DialogTestRunner PROPERTY FOLDER Tests)
battlefield_set_warnings(DialogTestRunner)

add_test(NAME DialogTests COMMAND DialogTestRunner --quiet)
