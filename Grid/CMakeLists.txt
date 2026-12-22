# Project 0: Grid.dll - the tile grid, pathing, line of sight and unit placement (pure C++20, no dependencies).
# Battlefield.dll links against it; BattlefieldGame gets it through the Battlefield package.

add_library(Grid SHARED
  Private/Platform/GridLog.cpp
  Private/Core/Grid.cpp
  Private/Core/GridEntity.cpp
  Private/Core/HeightMap.cpp
  Private/Core/TerrainEdit.cpp
  Private/Core/Landforms.cpp
  Private/Core/TerrainCodec.cpp
  Private/Math/GridMath.cpp
  Private/Math/GridShapes.cpp
)
add_library(Grid::Grid ALIAS Grid)

target_include_directories(Grid
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
          $<INSTALL_INTERFACE:include/Grid>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_compile_features(Grid PUBLIC cxx_std_20)
target_compile_definitions(Grid PRIVATE GRID_EXPORTS)

# Same rule as Battlefield: Debug binaries get a "d" suffix so Debug and Release share one install prefix.
set_target_properties(Grid PROPERTIES DEBUG_POSTFIX d INSTALL_RPATH "${BATTLEFIELD_INSTALL_RPATH}")

battlefield_set_warnings(Grid)

# --- Installable CMake package: find_package(Grid CONFIG) gives Grid::Grid ---
include(CMakePackageConfigHelpers)

install(TARGETS Grid EXPORT GridTargets
  RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
# Headers go to include/Grid so they do not mix with Battlefield's headers in the same prefix.
install(DIRECTORY Public/ DESTINATION include/Grid)
install(EXPORT GridTargets NAMESPACE Grid:: FILE GridTargets.cmake
  DESTINATION lib/cmake/Grid)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/GridConfig.cmake
  "include(\"\${CMAKE_CURRENT_LIST_DIR}/GridTargets.cmake\")
")
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/GridConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/GridConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/GridConfigVersion.cmake
  DESTINATION lib/cmake/Grid)
