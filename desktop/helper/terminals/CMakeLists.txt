# Terminal adapters for pet-helper (owner: agent C). QtCore only.
# Defines the static library `pet_terminals`; desktop/helper/CMakeLists.txt links it.
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(pet_terminals LANGUAGES CXX)
endif()
if(NOT TARGET Qt6::Core)
    find_package(Qt6 REQUIRED COMPONENTS Core)
endif()

add_library(pet_terminals STATIC
    terminal.h
    terminals.cpp
    textgrid.h textgrid.cpp
    calibration.h calibration.cpp
    procrun.h procrun.cpp
    winfo.h winfo_qt.cpp
    wezterm_logic.h wezterm_logic.cpp
    wezterm.h wezterm.cpp
    uia_logic.h uia_logic.cpp
    uia.h uia.cpp
    debug.h debug.cpp
)
target_include_directories(pet_terminals PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(pet_terminals PUBLIC Qt6::Core)
set_target_properties(pet_terminals PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON AUTOMOC OFF)

if(WIN32)
    # Plain Win32 / COM code (no Qt) so it can be syntax-checked with mingw on Linux.
    target_sources(pet_terminals PRIVATE win/winapi.h win/winapi.cpp)
    target_compile_definitions(pet_terminals PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(pet_terminals PUBLIC ole32 oleaut32 dwmapi user32)
endif()

option(PET_TERMINALS_TESTS "Build terminal adapter unit tests" ON)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    enable_testing()   # standalone build of this directory
endif()
if(PET_TERMINALS_TESTS)
    add_subdirectory(tests)
endif()
