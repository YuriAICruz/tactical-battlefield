# Dialog.dll - conversations: graphs of lines and choices run as sessions (pure C++20, no dependencies).
# It holds no text, keys or drawing: clients plug those in.

add_library(Dialog SHARED
  Private/Core/DialogActions.cpp
  Private/Core/DialogEvents.cpp
  Private/Core/DialogFlow.cpp
  Private/Core/DialogInput.cpp
  Private/Core/DialogLifecycle.cpp
  Private/Core/DialogLine.cpp
  Private/Core/DialogManager.cpp
  Private/Core/DialogPresent.cpp
  Private/Core/DialogState.cpp
  Private/Core/DialogStorage.cpp
  Private/Core/DialogText.cpp
  Private/Core/DialogValidator.cpp
)
add_library(Dialog::Dialog ALIAS Dialog)

target_include_directories(Dialog
  PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Public>
          $<INSTALL_INTERFACE:include/Dialog>
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Private)

target_compile_features(Dialog PUBLIC cxx_std_20)
target_compile_definitions(Dialog PRIVATE DIALOG_EXPORTS)

# Same rule as Battlefield: Debug binaries get a "d" suffix so Debug and Release share one install prefix.
set_target_properties(Dialog PROPERTIES DEBUG_POSTFIX d INSTALL_RPATH "${BATTLEFIELD_INSTALL_RPATH}")

battlefield_set_warnings(Dialog)

# --- Installable CMake package: find_package(Dialog CONFIG) gives Dialog::Dialog ---
include(CMakePackageConfigHelpers)

install(TARGETS Dialog EXPORT DialogTargets
  RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)
install(DIRECTORY Public/ DESTINATION include/Dialog)
install(EXPORT DialogTargets NAMESPACE Dialog:: FILE DialogTargets.cmake
  DESTINATION lib/cmake/Dialog)

file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/DialogConfig.cmake
  "include(\"\${CMAKE_CURRENT_LIST_DIR}/DialogTargets.cmake\")
")
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/DialogConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/DialogConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/DialogConfigVersion.cmake
  DESTINATION lib/cmake/Dialog)
