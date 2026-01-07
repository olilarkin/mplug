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

# CMake modules
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# Options
option(MPLUG_BUILD_SHARED "Build shared library" ON)
option(MPLUG_BUILD_STATIC "Build static library" ON)
option(MPLUG_BUILD_TESTS "Build tests" ON)
option(MPLUG_BUILD_BENCHMARKS "Build benchmarks" OFF)
option(MPLUG_BUILD_EXAMPLES "Build examples" ON)
option(MPLUG_BUILD_WCLAP "Build WCLAP (WebAssembly) plugins" OFF)
option(MPLUG_BUILD_WCLAP_HOST "Build WCLAP host example (requires Wasmtime)" OFF)
option(MPLUG_BUILD_AUV3 "Build AudioUnit v3 app extensions (requires Xcode generator)" OFF)

# WCLAP requires Emscripten
if(MPLUG_BUILD_WCLAP)
  if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "MPLUG_BUILD_WCLAP requires Emscripten. Use: emcmake cmake -DMPLUG_BUILD_WCLAP=ON ...")
  endif()
  include(MPlugWClap)
endif()

# Dependencies
add_subdirectory(modules/clap)
add_subdirectory(modules/clap-helpers)

# CHOC (header-only)
add_library(choc INTERFACE)
target_include_directories(choc INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/modules/choc)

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
