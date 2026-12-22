# The automation tests of Dialog.dll: one console runner, linking Dialog only.

add_executable(DialogTestRunner
  Runner/main.cpp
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

target_include_directories(DialogTestRunner PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)
target_link_libraries(DialogTestRunner PRIVATE Dialog)
set_property(TARGET DialogTestRunner PROPERTY FOLDER Tests)

# C4100: every test body keeps the `Parameters` argument of the automation API.
battlefield_set_warnings(DialogTestRunner
  MSVC_EXTRA /wd4100
  OTHER_EXTRA -Wno-unused-parameter)

add_test(NAME DialogTests COMMAND DialogTestRunner --quiet)
