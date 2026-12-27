# DesktopPet executable: Main.qml + the shared pet QML compiled into resources
# (qrc:/pet/), the Quickshell compat layer, tray, IPC and full-screen watcher.
qt_add_executable(DesktopPet WIN32
  main.cpp
  ipc.h ipc.cpp
  petapp.h petapp.cpp
  win_native.h win_native.cpp
)
target_compile_definitions(DesktopPet PRIVATE DESKTOP_PET_VERSION="${PROJECT_VERSION}")
target_link_libraries(DesktopPet PRIVATE quickshell_compat Qt6::Widgets Qt6::Network)
if(WIN32)
  target_link_libraries(DesktopPet PRIVATE user32 shell32)
elseif(APPLE)
  target_link_libraries(DesktopPet PRIVATE pet_mac)
  target_sources(DesktopPet PRIVATE mac/DesktopPet.icns)
  set_source_files_properties(mac/DesktopPet.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(DesktopPet PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/mac/Info.plist.in)
endif()

# Shared files, byte-for-byte the ones the Omarchy plugin uses.
set(PET_SHARED_QML
  ${DESKTOP_PET_REPO_ROOT}/PetCore.qml
  ${DESKTOP_PET_REPO_ROOT}/PetMenu.qml
  ${DESKTOP_PET_REPO_ROOT}/PetBall.qml
  ${DESKTOP_PET_REPO_ROOT}/PetStore.qml
  ${DESKTOP_PET_REPO_ROOT}/PetBuddy.qml
  ${DESKTOP_PET_REPO_ROOT}/Sprites.js
)
qt_add_resources(DesktopPet "pet_shared" PREFIX "/pet" BASE ${DESKTOP_PET_REPO_ROOT} FILES ${PET_SHARED_QML})
qt_add_resources(DesktopPet "pet_main" PREFIX "/pet" FILES Main.qml)

# Host adapter (agent D): everything in hosts/ lands next to PetCore in qrc:/pet/.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/hosts/WindowsHost.qml")
  file(GLOB PET_HOST_FILES CONFIGURE_DEPENDS
       "${CMAKE_CURRENT_SOURCE_DIR}/hosts/*.qml" "${CMAKE_CURRENT_SOURCE_DIR}/hosts/*.js")
  qt_add_resources(DesktopPet "pet_hosts" PREFIX "/pet" BASE "${CMAKE_CURRENT_SOURCE_DIR}/hosts"
                   FILES ${PET_HOST_FILES})
endif()

install(TARGETS DesktopPet
  RUNTIME DESTINATION ${DESKTOP_PET_INSTALL_BINDIR}
  BUNDLE DESTINATION .)

if(DESKTOP_PET_BUILD_TESTS)
  add_subdirectory(tests)
endif()
