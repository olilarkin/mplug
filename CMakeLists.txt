cmake_minimum_required(VERSION 3.21)

project(mplug
  VERSION 0.1.0
  DESCRIPTION "Modern cross-platform audio plugin framework"
  LANGUAGES CXX C
)

# Enable Objective-C++ only on Apple platforms
if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Apple deployment targets
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "15.0" CACHE STRING "Minimum macOS version")
  set(CMAKE_XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "26.0" CACHE STRING "Minimum iOS version")
  set(CMAKE_XCODE_ATTRIBUTE_XROS_DEPLOYMENT_TARGET "26.0" CACHE STRING "Minimum visionOS version")
endif()

# CMake modules - add to module path for both local and parent scope
# (Parent scope propagation needed when used via FetchContent/add_subdirectory)
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  # Being used as a subdirectory - propagate module path to parent
  set(CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH}" PARENT_SCOPE)
endif()

# MPlug source directory - used by CMake modules for path resolution
# This allows MPlug to work both in-tree and via FetchContent
set(MPLUG_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" CACHE INTERNAL "MPlug source directory")

# Install directories (needed early for generator expressions)
include(GNUInstallDirs)

# Options
option(MPLUG_BUILD_SHARED "Build shared library" ON)
option(MPLUG_BUILD_STATIC "Build static library" ON)
option(MPLUG_BUILD_TESTS "Build tests" ON)
option(MPLUG_BUILD_BENCHMARKS "Build benchmarks" OFF)
option(MPLUG_BUILD_EXAMPLES "Build examples" ON)
option(MPLUG_BUILD_WCLAP "Build WCLAP (WebAssembly) plugins" OFF)
option(MPLUG_BUILD_WCLAP_HOST "Build WCLAP host example (requires Wasmtime)" OFF)
option(MPLUG_BUILD_AUV3 "Build AudioUnit v3 app extensions (requires Xcode generator)" OFF)
option(MPLUG_ENABLE_FAUST "Enable Faust DSP support (requires libfaust for development mode)" OFF)
option(MPLUG_ENABLE_SFIZZ "Enable sfizz sampler support" OFF)

# WCLAP requires Emscripten
if(MPLUG_BUILD_WCLAP)
  if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "MPLUG_BUILD_WCLAP requires Emscripten. Use: emcmake cmake -DMPLUG_BUILD_WCLAP=ON ...")
  endif()
  include(MPlugWClap)
endif()

# Faust DSP support
if(MPLUG_ENABLE_FAUST)
  include(MPlugFaust)
endif()

# Sfizz sampler support
if(MPLUG_ENABLE_SFIZZ AND NOT EMSCRIPTEN)
  # Configure sfizz build options to minimize dependencies
  set(SFIZZ_JACK OFF CACHE BOOL "" FORCE)
  set(SFIZZ_RENDER OFF CACHE BOOL "" FORCE)
  set(SFIZZ_SHARED OFF CACHE BOOL "" FORCE)
  set(SFIZZ_TESTS OFF CACHE BOOL "" FORCE)
  set(SFIZZ_BENCHMARKS OFF CACHE BOOL "" FORCE)
  set(SFIZZ_DEMOS OFF CACHE BOOL "" FORCE)
  set(SFIZZ_DEVTOOLS OFF CACHE BOOL "" FORCE)
  set(SFIZZ_LV2 OFF CACHE BOOL "" FORCE)
  set(SFIZZ_LV2UI OFF CACHE BOOL "" FORCE)
  set(SFIZZ_VST OFF CACHE BOOL "" FORCE)
  set(SFIZZ_AU OFF CACHE BOOL "" FORCE)
  set(SFIZZ_PUREDATA OFF CACHE BOOL "" FORCE)
  set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
  # Propagate C++20 standard to Abseil (sfizz dependency)
  set(ABSL_PROPAGATE_CXX_STD ON CACHE BOOL "" FORCE)
  # Enable CXX extensions for sfizz (needed for hex float literals)
  set(_SAVED_CXX_EXTENSIONS ${CMAKE_CXX_EXTENSIONS})
  set(CMAKE_CXX_EXTENSIONS ON)
  add_subdirectory(modules/sfizz)
  set(CMAKE_CXX_EXTENSIONS ${_SAVED_CXX_EXTENSIONS})
endif()

# Dependencies (skip if already provided by consumer via FetchContent)
if(NOT TARGET clap)
  add_subdirectory(modules/clap)
endif()
if(NOT TARGET clap-helpers)
  add_subdirectory(modules/clap-helpers)
endif()

# CHOC (header-only) - skip if already provided
if(NOT TARGET choc)
  add_library(choc INTERFACE)
  target_include_directories(choc INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/modules/choc>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_DATADIR}/mplug/choc>
  )
endif()

# libremidi (MIDI 2.0 support) - only needed for native builds (standalone apps)
if(NOT EMSCRIPTEN)
  set(LIBREMIDI_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(LIBREMIDI_TESTS OFF CACHE BOOL "" FORCE)
  add_subdirectory(modules/libremidi)
endif()

if(MPLUG_BUILD_TESTS)
  add_subdirectory(modules/catch2)
endif()

if(MPLUG_BUILD_BENCHMARKS)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  add_subdirectory(modules/benchmark)
endif()

# Core headers (sources added as needed)
set(MPLUG_HEADERS
  include/mplug/mplug.h
  include/mplug/mplug_plugin.h
  include/mplug/mplug_types.h
)

# Function to configure mplug target
function(configure_mplug_target target_name)
  target_include_directories(${target_name}
    PUBLIC
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/src
  )

  target_link_libraries(${target_name}
    PUBLIC
      choc
      clap
      clap-helpers
  )

  if(APPLE)
    target_link_libraries(${target_name}
      PRIVATE
        "-framework Foundation"
        "-framework CoreFoundation"
        "-framework AudioToolbox"
    )
    set_target_properties(${target_name} PROPERTIES
      XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC YES
    )
  endif()

  target_compile_options(${target_name}
    PRIVATE
      $<$<CXX_COMPILER_ID:Clang,AppleClang,GNU>:-Wall -Wextra -Wpedantic>
      $<$<CXX_COMPILER_ID:MSVC>:/W4>
  )
endfunction()

# Static library (header-only for now, but keeping as INTERFACE)
if(MPLUG_BUILD_STATIC)
  add_library(mplug_static INTERFACE)
  target_include_directories(mplug_static
    INTERFACE
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
  )
  target_link_libraries(mplug_static INTERFACE choc)
  add_library(mplug::static ALIAS mplug_static)
endif()

# Shared library (header-only for now, but keeping as INTERFACE)
if(MPLUG_BUILD_SHARED)
  add_library(mplug_shared INTERFACE)
  target_include_directories(mplug_shared
    INTERFACE
      $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
      $<INSTALL_INTERFACE:include>
  )
  target_link_libraries(mplug_shared INTERFACE choc)
  add_library(mplug::shared ALIAS mplug_shared)
endif()

# Default alias (prefer static)
if(MPLUG_BUILD_STATIC)
  add_library(mplug::mplug ALIAS mplug_static)
elseif(MPLUG_BUILD_SHARED)
  add_library(mplug::mplug ALIAS mplug_shared)
endif()

# Tests
if(MPLUG_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

# Examples
if(MPLUG_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()

# Validators (for testing plugins)
include(MPlugValidators)

# Installation and export configuration
include(CMakePackageConfigHelpers)

# Install public headers
install(DIRECTORY include/mplug
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Install CMake modules
install(DIRECTORY cmake/
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mplug
        FILES_MATCHING
        PATTERN "*.cmake"
        PATTERN "*.in"
        PATTERN "templates/*")

# Install format adapter sources (needed for entry point generation)
install(DIRECTORY src/formats/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/mplug/formats)

# Install templates (Plist, AUv3 host)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/templates)
  install(DIRECTORY templates/
          DESTINATION ${CMAKE_INSTALL_DATADIR}/mplug/templates)
endif()

# Install CHOC (bundled dependency)
install(DIRECTORY modules/choc/
        DESTINATION ${CMAKE_INSTALL_DATADIR}/mplug/choc)

# Export targets (including choc since mplug targets link to it)
set(_MPLUG_EXPORT_TARGETS choc)
if(MPLUG_BUILD_STATIC)
  list(APPEND _MPLUG_EXPORT_TARGETS mplug_static)
endif()
if(MPLUG_BUILD_SHARED)
  list(APPEND _MPLUG_EXPORT_TARGETS mplug_shared)
endif()

if(_MPLUG_EXPORT_TARGETS)
  install(TARGETS ${_MPLUG_EXPORT_TARGETS}
          EXPORT mplugTargets
          INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

  install(EXPORT mplugTargets
          FILE mplugTargets.cmake
          NAMESPACE mplug::
          DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mplug)
endif()

# Generate and install config files
configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/mplugConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/mplugConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mplug
    PATH_VARS CMAKE_INSTALL_INCLUDEDIR CMAKE_INSTALL_DATADIR
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/mplugConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/mplugConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/mplugConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/mplug)
