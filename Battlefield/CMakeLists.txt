# Project 1: Battlefield.dll - the turn based tactical battle core (pure C++20, no engine dependency).

add_library(Battlefield SHARED
  Private/Platform/BattlefieldLog.cpp
  Private/Core/BaseUnit.cpp
  Private/Core/BattleController.cpp
  Private/Core/BattleHistory.cpp
  Private/Core/BattleStateCodec.cpp
  Private/Core/BattleQueries.cpp
  Private/Core/BattlefieldData.cpp
  Private/Spatial/Battlefield.cpp
  Private/Spatial/BattlefieldZones.cpp
  Private/Spatial/BattlefieldElevation.cpp
  Private/Spatial/BattlefieldObjects.cpp
  Private/Spatial/BattlefieldCover.cpp
  Private/Spatial/BattlefieldLayers.cpp
  Private/Spatial/BattlefieldMovement.cpp
  Private/Spatial/BattlefieldStructures.cpp
  Private/Spatial/BattlefieldBuildings.cpp
  Private/Spatial/BattlefieldCodec.cpp
  Private/Core/Campaign.cpp
  Private/Core/Conversation.cpp
  Private/Core/TeamSystem.cpp
  Private/Core/TextSequence.cpp
  Private/Core/Troupe.cpp
  Private/Core/StatusEffects/BaseStatusEffect.cpp
  Private/Core/StatusEffects/StatusEffect.cpp
)

# The grid lives in Grid.dll. PUBLIC: Battlefield's headers expose FGrid, FGridEntity and ETeams.
target_link_libraries(Battlefield PUBLIC Grid)

target_include_directories(Battlefield
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
          $<INSTALL_INTERFACE:include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_compile_features(Battlefield PUBLIC cxx_std_20)
target_compile_definitions(Battlefield PRIVATE BATTLEFIELD_EXPORTS)

# Debug and Release share one install prefix (dist): the Debug binaries get a "d" suffix (Battlefieldd.dll/.lib)
# so the second install does not overwrite the first. find_package(Battlefield) picks the right one per config.
set_target_properties(Battlefield PROPERTIES DEBUG_POSTFIX d INSTALL_RPATH "${BATTLEFIELD_INSTALL_RPATH}")

battlefield_set_warnings(Battlefield)

# --- Installable CMake package: find_package(Battlefield CONFIG) gives Battlefield::Battlefield ---
include(CMakePackageConfigHelpers)

install(TARGETS Battlefield EXPORT BattlefieldTargets
  RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY Public/ DESTINATION include)
install(EXPORT BattlefieldTargets NAMESPACE Battlefield:: FILE BattlefieldTargets.cmake
  DESTINATION lib/cmake/Battlefield)

# The package needs Grid.dll's package: it sits next to this one in lib/cmake unless the client already set Grid_DIR.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/BattlefieldConfig.cmake
  "include(CMakeFindDependencyMacro)
if(NOT Grid_DIR)
  set(Grid_DIR \"\${CMAKE_CURRENT_LIST_DIR}/../Grid\")
endif()
find_dependency(Grid CONFIG)
include(\"\${CMAKE_CURRENT_LIST_DIR}/BattlefieldTargets.cmake\")
")
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/BattlefieldConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/BattlefieldConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/BattlefieldConfigVersion.cmake
  DESTINATION lib/cmake/Battlefield)
