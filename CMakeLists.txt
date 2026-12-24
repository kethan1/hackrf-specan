cmake_minimum_required(VERSION 3.21)
project(hackrf-specan VERSION 0.2.0 LANGUAGES C CXX)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS Debug Release RelWithDebInfo MinSizeRel)
endif()

option(SPECAN_BUILD_GUI "Build the hackrf-specan application" ON)
option(SPECAN_BUILD_TESTS "Build the unit tests" ON)
option(SPECAN_BUILD_BENCH "Build the benchmarks" OFF)
set(SPECAN_SANITIZE "" CACHE STRING "Sanitizers to build with, e.g. address,undefined or thread")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake/modules)
include(SpecanTarget)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FFTW3F REQUIRED IMPORTED_TARGET fftw3f)

add_subdirectory(src/core)
add_subdirectory(src/device)
add_subdirectory(src/display)
add_subdirectory(src/engine)
add_subdirectory(src/recording)
add_subdirectory(src/cli)

if (SPECAN_BUILD_GUI)
  add_subdirectory(src/ui)
endif()

if (SPECAN_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if (SPECAN_BUILD_BENCH)
  add_subdirectory(bench)
endif()
