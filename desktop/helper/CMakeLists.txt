# pet-helper: console executable replacing `python3 -I scripts/helper.py` on Windows.
# QtCore only. Builds standalone (cmake -S desktop/helper) or via desktop/CMakeLists.txt.
#
# Sub-directories owned by other agents (optional; stubs are used until they exist):
#   terminals/CMakeLists.txt  should define a library target `pet_terminals` implementing
#                             terminalAdapters()/knownUnsupportedTerminals() (terminal.h)
#   features/CMakeLists.txt   should define a library target `pet_features` implementing
#                             cmdDockInfo/cmdDockSteal/cmdDockRestore/cmdTalk (features.h)
# Both may link `pet_helper_core` (adapter.h types, detectCompositor()). If a directory has
# a CMakeLists.txt but no such target, its *.cpp files are compiled into pet-helper.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(pet-helper LANGUAGES CXX)
    enable_testing()
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT TARGET Qt6::Core)
    find_package(Qt6 REQUIRED COMPONENTS Core)
endif()

# ---------------------------------------------------------------- core library
add_library(pet_helper_core STATIC
    adapter.h
    compositor_ext.h
    helper_core.h helper_core.cpp
    detect.cpp
    fake/fake_fixture.h fake/fake_fixture.cpp
    fake/fake_compositor.h fake/fake_compositor.cpp
    fake/fake_terminal.h fake/fake_terminal.cpp
    win/qt_screen_model.h
    win/dpi_awareness.cpp
)
target_include_directories(pet_helper_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(pet_helper_core PUBLIC Qt6::Core)
if(WIN32)
    target_sources(pet_helper_core PRIVATE
        win/win_compositor.h win/win_compositor.cpp
        win/monitor_names.h win/monitor_names.cpp)
    target_compile_definitions(pet_helper_core PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN
        _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_link_libraries(pet_helper_core PUBLIC user32 dwmapi shcore shell32 setupapi advapi32)
endif()

if(APPLE)
    # Also linked by DesktopPet itself, for the full-screen check.
    enable_language(OBJCXX)
    add_library(pet_mac STATIC adapter.h compositor_ext.h
        mac/mac_compositor.h mac/mac_compositor.mm mac/mac_dock.h mac/mac_dock.mm)
    set_target_properties(pet_mac PROPERTIES AUTOMOC OFF)
    target_compile_options(pet_mac PRIVATE -fobjc-arc)
    target_include_directories(pet_mac PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(pet_mac PUBLIC Qt6::Core "-framework AppKit" "-framework CoreGraphics")
    target_link_libraries(pet_helper_core PUBLIC pet_mac)
endif()

# ---------------------------------------------------------------- terminals / features
set(_pet_helper_extra_sources "")
set(_pet_helper_extra_libs "")
foreach(_part terminals features)
    set(_target pet_${_part})
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_part}/CMakeLists.txt)
        add_subdirectory(${_part})
        if(TARGET ${_target})
            list(APPEND _pet_helper_extra_libs ${_target})
        else()
            file(GLOB _srcs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${_part}/*.cpp)
            list(APPEND _pet_helper_extra_sources ${_srcs})
        endif()
    else()
        message(STATUS "pet-helper: ${_part}/ has no CMakeLists.txt yet, using ${_part}_stub.cpp")
        list(APPEND _pet_helper_extra_sources ${CMAKE_CURRENT_SOURCE_DIR}/${_part}_stub.cpp)
    endif()
endforeach()

# ---------------------------------------------------------------- executable
add_executable(pet-helper main.cpp ${_pet_helper_extra_sources})
target_link_libraries(pet-helper PRIVATE ${_pet_helper_extra_libs} pet_helper_core)
if(WIN32)
    # Console subsystem (no WIN32_EXECUTABLE): QProcess captures stdout; Qt launches it with
    # CREATE_NO_WINDOW from a GUI parent, so no console flashes.
    if(MSVC)
        target_sources(pet-helper PRIVATE win/pet-helper.manifest)
    endif()
endif()
if(NOT DESKTOP_PET_INSTALL_BINDIR)  # standalone build
  install(TARGETS pet-helper RUNTIME DESTINATION bin)
endif()

# ---------------------------------------------------------------- tests
option(PET_HELPER_TESTS "Build pet-helper tests" ON)
if(PET_HELPER_TESTS)
    add_executable(test_qt_screen_model fake/tests/test_qt_screen_model.cpp)
    target_link_libraries(test_qt_screen_model PRIVATE pet_helper_core)
    add_test(NAME pet_helper_qt_screen_model COMMAND test_qt_screen_model)

    # The parity test imports the Linux helper.py (POSIX-only), so it runs on the Linux CI job only.
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND NOT WIN32)
        add_test(NAME pet_helper_parity
            COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/fake/tests/test_helper_parity.py
                    $<TARGET_FILE:pet-helper>
                    ${CMAKE_CURRENT_SOURCE_DIR}/../../scripts
                    ${CMAKE_CURRENT_SOURCE_DIR}/fake/fixtures)
    endif()
endif()
