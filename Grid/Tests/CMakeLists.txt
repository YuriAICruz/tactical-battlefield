# GridStandaloneTests: links Grid only (no Battlefield, no test framework). Added from the root CMakeLists when
# BATTLEFIELD_BUILD_TESTS is on, after enable_testing().
add_executable(GridStandaloneTests main.cpp)
target_link_libraries(GridStandaloneTests PRIVATE Grid)
set_property(TARGET GridStandaloneTests PROPERTY FOLDER Tests)

battlefield_set_warnings(GridStandaloneTests)

add_test(NAME GridStandaloneTests COMMAND GridStandaloneTests)
