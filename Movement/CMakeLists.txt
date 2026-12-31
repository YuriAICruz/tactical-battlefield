# Movement.dll: walking, facing, interaction and pushing on top of Grid.dll (feature 39). Links Grid only, never
# Battlefield.

add_library(Movement SHARED
  Private/Core/MovementFacade.cpp
  Private/Core/MovementSystem.cpp
  Private/Core/MovementInput.cpp
  Private/Core/MovementScript.cpp
  Private/Core/MovementInteraction.cpp
  Private/Core/MovementPush.cpp
  Private/Core/MovementSnapshot.cpp
)
add_library(Movement::Movement ALIAS Movement)

target_include_directories(Movement
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
          $<INSTALL_INTERFACE:include/Movement>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_link_libraries(Movement PUBLIC Grid)
target_compile_features(Movement PUBLIC cxx_std_20)
target_compile_definitions(Movement PRIVATE MOVEMENT_EXPORTS)
set_target_properties(Movement PROPERTIES DEBUG_POSTFIX d INSTALL_RPATH "${BATTLEFIELD_INSTALL_RPATH}")

battlefield_set_warnings(Movement)

# --- Installable CMake package: find_package(Movement CONFIG) gives Movement::Movement ---
include(CMakePackageConfigHelpers)

install(TARGETS Movement EXPORT MovementTargets
  RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY Public/ DESTINATION include/Movement)
install(EXPORT MovementTargets NAMESPACE Movement:: FILE MovementTargets.cmake
  DESTINATION lib/cmake/Movement)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/MovementConfig.cmake
  "include(CMakeFindDependencyMacro)
if(NOT Grid_DIR)
  set(Grid_DIR \"\${CMAKE_CURRENT_LIST_DIR}/../Grid\")
endif()
find_dependency(Grid CONFIG)
include(\"\${CMAKE_CURRENT_LIST_DIR}/MovementTargets.cmake\")
")
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/MovementConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/MovementConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/MovementConfigVersion.cmake
  DESTINATION lib/cmake/Movement)
