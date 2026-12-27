# pet_features: dock-info / dock-steal / dock-restore (visual-only goblin heist)
# and talk (the brain). QtCore only. Owned by the features agent (D).
#
# Link note for the helper: talk's optional brainContext calls detectCompositor()
# from ../adapter.h, so pet-helper must link pet_features together with the
# adapter implementation (as it does anyway).
cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(pet_features LANGUAGES CXX)   # standalone build (tests on Linux)
endif()

if(NOT TARGET Qt6::Core)
  find_package(Qt6 REQUIRED COMPONENTS Core)
endif()

add_library(pet_features STATIC
  features.h
  features_internal.h
  features.cpp
  common.cpp
  dock.cpp
  talk.cpp
)
# NOTE: never put this directory itself on the include path: "features.h" would
# shadow glibc's <features.h>. Consumers write #include "features/features.h".
target_include_directories(pet_features PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(pet_features PUBLIC Qt6::Core)
if(APPLE AND TARGET pet_mac)
  target_link_libraries(pet_features PRIVATE pet_mac)
  target_compile_definitions(pet_features PRIVATE PET_HAVE_MAC_DOCK)
endif()
target_compile_features(pet_features PUBLIC cxx_std_17)
set_target_properties(pet_features PROPERTIES AUTOMOC OFF)

option(PET_FEATURES_TESTS "Build pet_features unit tests" ON)
if(PET_FEATURES_TESTS AND NOT CMAKE_CROSSCOMPILING)
  enable_testing()
  add_subdirectory(tests)
endif()
