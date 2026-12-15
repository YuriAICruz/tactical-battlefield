# GridStandaloneTests: links Grid only (no Battlefield, no test framework). Added from the root CMakeLists when
# BATTLEFIELD_BUILD_TESTS is on, after enable_testing().
add_executable(GridStandaloneTests main.cpp)
target_link_libraries(GridStandaloneTests PRIVATE Grid)
set_property(TARGET GridStandaloneTests PROPERTY FOLDER Tests)

if(MSVC)
  target_compile_options(GridStandaloneTests PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(GridStandaloneTests PRIVATE -Wall -Wextra)
endif()

add_test(NAME GridStandaloneTests COMMAND GridStandaloneTests)
