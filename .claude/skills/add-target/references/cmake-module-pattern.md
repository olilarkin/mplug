# CMake Module Pattern

Every target has a CMake module at `cmake/MPlugXxx.cmake` defining a `mplug_add_xxx()` function. This document shows the anatomy with annotated examples.

## Minimal Example: CLI Target

`cmake/MPlugCli.cmake` is the simplest target (~100 lines). It creates an executable with platform-specific audio library linking.

### Key sections:

```cmake
function(mplug_add_cli target_name)
  # 1. PARSE ARGUMENTS
  cmake_parse_arguments(CLI "" "PLUGIN_CLASS;PLUGIN_HEADER" "SOURCES" ${ARGN})

  # 2. VALIDATE
  if(NOT CLI_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_cli: PLUGIN_CLASS is required")
  endif()

  # 3. GENERATE ENTRY POINT (platform-aware extension)
  if(APPLE)
    set(CLI_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_cli_entry.mm")  # .mm for ObjC++
  else()
    set(CLI_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_cli_entry.cpp")
  endif()
  file(WRITE "${CLI_ENTRY_FILE}"
"#include \"${CLI_PLUGIN_HEADER}\"
#include \"mplug_cli_main.h\"
MPLUG_CLI(${CLI_PLUGIN_CLASS})
")

  # 4. CREATE TARGET (executable for CLI)
  add_executable(${target_name} ${CLI_SOURCES} ${CLI_ENTRY_FILE})

  # 5. STANDARD SETUP
  target_compile_features(${target_name} PRIVATE cxx_std_20)
  target_include_directories(${target_name} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MPLUG_SOURCE_DIR}/include
    ${MPLUG_SOURCE_DIR}/src/formats/cli
  )
  target_link_libraries(${target_name} PRIVATE choc)
  target_compile_definitions(${target_name} PRIVATE MPLUG_BUILDING_CLI=1)

  # 6. OUTPUT DIRECTORY
  set_target_properties(${target_name} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
  )

  # 7. PLATFORM-SPECIFIC LINKING
  if(APPLE)
    # CoreAudio, CoreMIDI, AudioToolbox, CoreFoundation, AppKit
  elseif(WIN32)
    # winmm, ole32, oleaut32, ksuser, mfplat, mfuuid
  else()
    # pthread, asound (ALSA)
  endif()
endfunction()
```

**Takeaways:**
- No opt-in guard (always built)
- No external SDK dependency
- No bundle/plist (just an executable)
- Platform-specific framework linking is common

## Complex Example: Max/MSP Target

`cmake/MPlugMax.cmake` (~370 lines) demonstrates SDK fetching, bundle creation, help file generation, and deployment.

### Key sections:

```cmake
# 1. SDK MANAGEMENT (top-level, before function)
set(MPLUG_MIN_API_DIR "" CACHE PATH "Path to local min-api checkout")

function(_mplug_require_min_api)
  if(TARGET mplug_min_api_ready)
    return()  # Already set up (idempotent!)
  endif()
  if(MPLUG_MIN_API_DIR)
    set(_root "${MPLUG_MIN_API_DIR}")  # Use local checkout
  else()
    FetchContent_Declare(mplug_min_api ...)  # Download from GitHub
    FetchContent_Populate(mplug_min_api)
  endif()
  # Create INTERFACE target for includes
  add_library(mplug_min_api_ready INTERFACE)
  target_include_directories(mplug_min_api_ready INTERFACE ${C74_INCLUDES})
endfunction()

# 2. MAIN FUNCTION
function(mplug_add_max target_name)
  # Opt-in guard
  if(NOT MPLUG_BUILD_MAX)
    return()
  endif()
  # Platform guard
  if(NOT APPLE AND NOT WIN32)
    message(STATUS "Skipping ${target_name}: Max/MSP only on macOS and Windows")
    return()
  endif()

  # Ensure SDK is available
  _mplug_require_min_api()

  # Parse, validate, generate entry point...

  # 3. CREATE MODULE LIBRARY
  add_library(${target_name} MODULE ${MAX_SOURCES} ${MAX_ENTRY_FILE})

  # 4. macOS BUNDLE SETUP
  if(APPLE)
    configure_file("${MPLUG_SOURCE_DIR}/cmake/templates/Max-Info.plist.in" ...)
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "mxo"
      OUTPUT_NAME "${MAX_OBJECT_NAME}"
    )
    # Code signing, PkgInfo copy
  else()
    # Windows: .mxe64 suffix
    set_target_properties(${target_name} PROPERTIES PREFIX "" SUFFIX ".mxe64")
  endif()

  # 5. HELP FILE GENERATION (post-build custom command)
  add_executable(${target_name}MaxHelpGenerator EXCLUDE_FROM_ALL ...)
  add_dependencies(${target_name} ${target_name}MaxHelpGenerator)
  add_custom_command(TARGET ${target_name} POST_BUILD
    COMMAND $<TARGET_FILE:${target_name}MaxHelpGenerator> "${help_output}"
  )

  # 6. DEPLOYMENT
  if(MPLUG_MAX_DEPLOY_PATH)
    mplug_deploy_plugin(${target_name} FORMAT MAX ...)
  endif()
endfunction()
```

**Takeaways:**
- SDK management via FetchContent with local override
- Idempotent SDK setup using `if(TARGET ...)` guard
- macOS bundle with plist template
- Post-build steps (help generation, code signing, PkgInfo)
- Deployment integration

## Plugin Format Example: CLAP/VST3

Plugin format modules follow an even more specific pattern:

```cmake
function(mplug_add_clap target_name)
  # Parse: PLUGIN_CLASS, PLUGIN_HEADER, PLUGIN_ID, VENDOR, VERSION, DESCRIPTION, FEATURES, SOURCES

  # Generate entry point with format-specific metadata passed as compile definitions
  # or baked into the generated source

  # Create MODULE library
  add_library(${target_name} MODULE ...)

  # Bundle setup (macOS .clap bundle, Linux/Windows .clap suffix)
  if(APPLE)
    set_target_properties(${target_name} PROPERTIES BUNDLE TRUE BUNDLE_EXTENSION "clap")
    configure_file(CLAP-Info.plist.in ...)
  else()
    set_target_properties(${target_name} PROPERTIES PREFIX "" SUFFIX ".clap")
  endif()

  # Compile definitions for metadata (passed to adapter at compile time)
  target_compile_definitions(${target_name} PRIVATE
    MPLUG_CLAP_ID="${CLAP_PLUGIN_ID}"
    MPLUG_CLAP_DESCRIPTION="${CLAP_DESCRIPTION}"
  )

  # Deploy to system plugin folder
  mplug_deploy_plugin(${target_name} FORMAT CLAP ...)
endfunction()
```

## Common Patterns Across All Modules

| Pattern | Where | Notes |
|---------|-------|-------|
| `cmake_parse_arguments()` | Every module | Standard CMake argument parsing |
| `file(WRITE ...)` entry point | Every module | Generates source including plugin header + factory macro |
| `target_compile_features(... cxx_std_20)` | Every module | C++20 required |
| `target_include_directories(... ${MPLUG_SOURCE_DIR}/include)` | Every module | Public API headers |
| `target_include_directories(... ${MPLUG_SOURCE_DIR}/src/formats/xxx)` | Every module | Format adapter headers |
| `target_link_libraries(... choc)` | Most modules | CHOC utility library |
| `target_compile_definitions(... MPLUG_BUILDING_XXX=1)` | Every module | Format detection macro |
| `if(TARGET ...)` guards | Orchestrator | Handles graceful skipping |
| `message(STATUS "Skipping ...")` | Optional targets | User-visible skip reason |

## Target Type Selection

| Target type | CMake function | Output |
|-------------|---------------|--------|
| Plugin (DAW) | `add_library(... MODULE)` | .clap, .vst3, .component, .aaxplugin |
| Standalone app | `add_executable(...)` | .app (macOS), .exe (Windows) |
| CLI tool | `add_executable(...)` | binary in `out/` |
| Language binding | `nanobind_add_module(...)` or `add_library(... MODULE)` | .so/.pyd |
| Platform module | `add_library(... MODULE)` | .mxo/.mxe64 (Max) |
