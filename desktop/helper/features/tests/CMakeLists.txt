find_package(Qt6 COMPONENTS Test QUIET)
if(NOT Qt6Test_FOUND)
  message(STATUS "pet_features: Qt6::Test not found, unit tests disabled")
  return()
endif()
enable_testing()

# The tests use POSIX shell scripts as a fake `claude` and file:// URLs; Linux/macOS only.
if(WIN32)
  return()
endif()

add_executable(tst_features tst_features.cpp)
set_target_properties(tst_features PROPERTIES AUTOMOC ON)
target_link_libraries(tst_features PRIVATE pet_features Qt6::Test)
target_compile_definitions(tst_features PRIVATE PARITY_JSON="${CMAKE_CURRENT_SOURCE_DIR}/parity.json")
add_test(NAME pet_features COMMAND tst_features)

# WindowsHost.qml under the offscreen platform (lives here because the features
# agent owns desktop/app/hosts/WindowsHost.qml but not desktop/app/).
find_package(Qt6 COMPONENTS Gui Qml QUIET)
if(Qt6Qml_FOUND AND Qt6Gui_FOUND)
  get_filename_component(PET_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." ABSOLUTE)
  add_executable(tst_windowshost tst_windowshost.cpp)
  set_target_properties(tst_windowshost PROPERTIES AUTOMOC ON)
  target_link_libraries(tst_windowshost PRIVATE Qt6::Test Qt6::Gui Qt6::Qml)
  target_compile_definitions(tst_windowshost PRIVATE PET_REPO_ROOT="${PET_REPO_ROOT}")
  add_test(NAME windows_host COMMAND tst_windowshost)
  set_tests_properties(windows_host PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
