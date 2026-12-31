# Economy.dll - generic resources, accounts and a ledger (pure C++20). It depends on nothing, and nothing here depends
# on it: a client links it next to Battlefield.

add_library(Economy SHARED
  Private/Economy/Controls.cpp
  Private/Economy/Economy.cpp
  Private/Economy/Integrity.cpp
  Private/Economy/Loans.cpp
  Private/Economy/Market.cpp
  Private/Economy/Post.cpp
  Private/Economy/Resources.cpp
  Private/Economy/Rows.cpp
  Private/Economy/Storage.cpp
  Private/Economy/Trade.cpp
  Private/Economy/World.cpp
)
add_library(Economy::Economy ALIAS Economy)

target_include_directories(Economy
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
          $<INSTALL_INTERFACE:include>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_compile_features(Economy PUBLIC cxx_std_20)
target_compile_definitions(Economy PRIVATE ECONOMY_EXPORTS)

# Same rule as Battlefield: Debug binaries get a "d" suffix so Debug and Release share one install prefix.
set_target_properties(Economy PROPERTIES DEBUG_POSTFIX d INSTALL_RPATH "${BATTLEFIELD_INSTALL_RPATH}")

battlefield_set_warnings(Economy)

# --- Installable CMake package: find_package(Economy CONFIG) gives Economy::Economy ---
include(CMakePackageConfigHelpers)

install(TARGETS Economy EXPORT EconomyTargets
  RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY Public/ DESTINATION include)
install(EXPORT EconomyTargets NAMESPACE Economy:: FILE EconomyTargets.cmake
  DESTINATION lib/cmake/Economy)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/EconomyConfig.cmake
  "include(\"\${CMAKE_CURRENT_LIST_DIR}/EconomyTargets.cmake\")
")
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/EconomyConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/EconomyConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/EconomyConfigVersion.cmake
  DESTINATION lib/cmake/Economy)
