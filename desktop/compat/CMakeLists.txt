# Quickshell compatibility layer: QML modules Quickshell, Quickshell.Io and
# Quickshell.Wayland implemented with plain Qt Quick (see README.md).
add_library(quickshell_compat STATIC
  compathost.h compathost.cpp
  quickshell.h quickshell.cpp
  wayland.h
  io.h io.cpp
  log.h
  register.h register.cpp
)
target_include_directories(quickshell_compat PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(quickshell_compat PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
if(APPLE)
  target_sources(quickshell_compat PRIVATE mac/mac_window.h mac/mac_window.mm)
  target_link_libraries(quickshell_compat PUBLIC "-framework AppKit")
endif()
qt_add_resources(quickshell_compat "quickshell_compat_qml"
  PREFIX "/quickshell-compat"
  FILES Process.qml
)

if(DESKTOP_PET_BUILD_TESTS AND TARGET Qt6::Test)
  add_subdirectory(tests)
endif()
