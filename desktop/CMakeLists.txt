# Desktop Pet for Windows and macOS (and a Linux build of the same app, used for tests).
#   cmake -S desktop -B build -G Ninja && cmake --build build && ctest --test-dir build
# Outputs: build/bin/DesktopPet(.exe) and build/bin/pet-helper(.exe) side by side.
cmake_minimum_required(VERSION 3.21)
# Oldest macOS that Qt 6.8 supports. Must be set before project(); ignored elsewhere.
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS version")
project(DesktopPet VERSION 0.2.0 LANGUAGES CXX)
if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 17)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  set(CMAKE_OBJCXX_FLAGS "${CMAKE_OBJCXX_FLAGS} -fobjc-arc")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

option(DESKTOP_PET_BUILD_TESTS "Build the ctest suites" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Widgets Network)
if(DESKTOP_PET_BUILD_TESTS)
  find_package(Qt6 6.4 COMPONENTS Test)
endif()

# Qt 6.8's WrapOpenGL still links Apple's AGL framework, which newer macOS SDKs no
# longer ship ("ld: framework 'AGL' not found"). Nothing here uses AGL: drop it.
if(APPLE AND TARGET WrapOpenGL::WrapOpenGL)
  get_target_property(_pet_gl_libs WrapOpenGL::WrapOpenGL INTERFACE_LINK_LIBRARIES)
  if(_pet_gl_libs)
    list(FILTER _pet_gl_libs EXCLUDE REGEX "AGL")
    set_target_properties(WrapOpenGL::WrapOpenGL PROPERTIES INTERFACE_LINK_LIBRARIES "${_pet_gl_libs}")
  endif()
  unset(_pet_gl_libs)
endif()

# `cmake --install build --prefix X` puts DesktopPet and pet-helper in X/bin.
# All QML/JS is compiled into DesktopPet's resources: nothing else to ship
# except the Qt runtime (windeployqt). See app/README.md.
set(DESKTOP_PET_INSTALL_BINDIR bin)

# Everything that runs lands in one folder: DesktopPet next to pet-helper.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Repository root: the shared PetCore.qml & co. live there.
get_filename_component(DESKTOP_PET_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

if(MSVC)
  add_compile_options(/W3 /utf-8 /permissive-)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
endif()

if(DESKTOP_PET_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(compat)
add_subdirectory(app)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/helper/CMakeLists.txt")
  add_subdirectory(helper)
  if(APPLE AND TARGET pet-helper)
    # inside the app bundle, next to the DesktopPet executable (installed with the bundle)
    set_target_properties(pet-helper PROPERTIES RUNTIME_OUTPUT_DIRECTORY
      "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/DesktopPet.app/Contents/MacOS")
    add_dependencies(pet-helper DesktopPet)
  elseif(TARGET pet-helper)
    install(TARGETS pet-helper RUNTIME DESTINATION ${DESKTOP_PET_INSTALL_BINDIR})
  endif()
endif()
