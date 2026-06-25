---
name: Add New Target
description: >-
  This skill should be used when the user asks to "add a new target",
  "add a new format", "add a new plugin format", "create a Node module target",
  "add Python bindings", "add a new output format", "create a new CMake module
  for a target", or wants to add any new build target type to the MPLUG framework.
  Targets include plugin formats (like CLAP, VST3, AU), standalone outputs (App, CLI),
  language bindings (Python, Node), and platform-specific targets (Max/MSP, WCLAP).
---

# Add New Target

Add a new build target type to the MPLUG framework. Targets are the different output formats that a plugin can be built as -- plugin formats for DAWs, standalone apps, CLI tools, language bindings, or platform-specific integrations.

## Overview

Every MPLUG target consists of:
- **CMake module** (`cmake/MPlugXxx.cmake`) -- defines `mplug_add_xxx()` function
- **Format adapter** (`src/formats/xxx/mplug_xxx_adapter.h`) -- header-only template bridging the plugin to the target API
- **Entry point macro** (`src/formats/xxx/mplug_xxx_main.h`) -- macro generating boilerplate entry points
- **Orchestrator integration** (`cmake/MPlugPlugin.cmake`) -- wires the target into `mplug_add_plugin()`
- **Example integration** (`examples/*/CMakeLists.txt`) -- adds the target to example plugins

## Step 1: Determine Target Category

Targets fall into categories that affect their structure:

| Category | Examples | CMake target type | Has editor sources? | Has deploy path? |
|----------|----------|-------------------|---------------------|------------------|
| Plugin format | CLAP, VST3, AU, AAX | `MODULE` library | Yes (GUI_SOURCES) | Yes |
| Standalone output | App, CLI | Executable | App: yes, CLI: no | No |
| Language binding | Python, Node | Module/shared lib | No | No |
| Platform-specific | Max/MSP, WCLAP | Varies | Usually no | Yes (Max) |

Key decisions:
1. **Always-on vs opt-in**: Core formats (CLAP, VST3, CLI) build by default. Optional targets (Max, AUv3, WCLAP) require `MPLUG_BUILD_XXX=ON`.
2. **External SDK**: Does the target need an external SDK? If so, use FetchContent or a cache variable for a local checkout.
3. **Platform restrictions**: Which platforms does the target support? Add early guards.
4. **Bundle format**: Does the target produce a macOS bundle? If so, you need a plist template.

## Step 2: Create the CMake Module

Create `cmake/MPlugXxx.cmake`. This is the most important file -- it defines the `mplug_add_xxx()` function.

### Structure

Follow the pattern in `references/cmake-module-pattern.md`. The minimal structure is:

```cmake
# MPlugXxx.cmake
# CMake module for creating Xxx targets

function(mplug_add_xxx target_name)
  # 1. Early guard (opt-in targets)
  if(NOT MPLUG_BUILD_XXX)
    return()
  endif()

  # 2. Platform guard
  if(NOT APPLE AND NOT WIN32)
    message(STATUS "Skipping ${target_name}: Xxx only supported on macOS and Windows")
    return()
  endif()

  # 3. Parse arguments
  cmake_parse_arguments(XXX
    ""                                    # Boolean options
    "PLUGIN_CLASS;PLUGIN_HEADER;..."      # Single-value args
    "SOURCES"                             # Multi-value args
    ${ARGN}
  )

  # 4. Validate required args
  if(NOT XXX_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_xxx: PLUGIN_CLASS is required")
  endif()
  if(NOT XXX_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_xxx: PLUGIN_HEADER is required")
  endif()

  # 5. Set defaults
  if(NOT XXX_VERSION)
    set(XXX_VERSION "1.0.0")
  endif()

  # 6. Generate entry point source file
  set(XXX_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_xxx_entry.cpp")
  file(WRITE "${XXX_ENTRY_FILE}"
"// Auto-generated Xxx entry point for ${XXX_PLUGIN_CLASS}
#include \"${XXX_PLUGIN_HEADER}\"
#include \"mplug_xxx_main.h\"

MPLUG_XXX(${XXX_PLUGIN_CLASS})
")

  # 7. Create target (MODULE for plugins, add_executable for standalone)
  add_library(${target_name} MODULE
    ${XXX_SOURCES}
    ${XXX_ENTRY_FILE}
  )

  # 8. C++20 + include paths
  target_compile_features(${target_name} PRIVATE cxx_std_20)
  target_include_directories(${target_name} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${MPLUG_SOURCE_DIR}/include
    ${MPLUG_SOURCE_DIR}/src/formats/xxx
  )

  # 9. Link dependencies
  target_link_libraries(${target_name} PRIVATE choc)

  # 10. Compile definition
  target_compile_definitions(${target_name} PRIVATE MPLUG_BUILDING_XXX=1)

  # 11. Output directory
  set_target_properties(${target_name} PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/xxx"
  )

  # 12. Platform-specific bundle setup (if macOS bundle)
  # 13. Deployment (if applicable)
endfunction()
```

### SDK Dependencies

If the target requires an external SDK, follow the pattern from `cmake/MPlugMax.cmake` or `cmake/MPlugPython.cmake`:
- **FetchContent**: For SDKs available on GitHub (Max uses min-api, Python uses nanobind)
- **Cache variable**: `set(MPLUG_XXX_SDK_DIR "" CACHE PATH "Path to Xxx SDK")` for proprietary SDKs
- **find_package**: For system-installed dependencies (Python uses `find_package(Python)`)
- Always guard with availability checks and skip gracefully with `message(STATUS "Skipping ...")`

### macOS Bundle Targets

If the target produces a macOS bundle, create `cmake/templates/Xxx-Info.plist.in`:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleIdentifier</key>
  <string>@MPLUG_XXX_BUNDLE_IDENTIFIER@</string>
  <key>CFBundleVersion</key>
  <string>@MPLUG_XXX_VERSION@</string>
  <!-- ... format-specific keys -->
</dict>
</plist>
```

## Step 3: Create Format Adapter Headers

Create files in `src/formats/xxx/`. See `references/adapter-pattern.md` for detailed patterns.

### Required: Entry Point Macro (`mplug_xxx_main.h`)

Every target needs a macro that generates the entry point boilerplate. This is what the auto-generated entry point source file calls.

```cpp
#pragma once

#include "mplug_xxx_adapter.h"

// Macro generating entry point for Xxx format
// Usage: MPLUG_XXX(PluginClass)
#define MPLUG_XXX(PluginClass) \
  /* format-specific entry point code using mplug::xxx::XxxAdapter<PluginClass> */
```

### Required: Adapter Template (`mplug_xxx_adapter.h`)

Header-only template class that bridges between the MPLUG plugin API and the target's native API. The adapter is parameterized by the plugin class.

```cpp
#pragma once

#include <mplug/mplug_plugin.h>

namespace mplug::xxx
{

template<Plugin PluginType>
class XxxAdapter
{
public:
  // Bridge MPLUG plugin lifecycle to target API:
  // - Constructor: create plugin instance
  // - prepare/reset: map to target's initialization
  // - process: convert target audio buffers <-> MPLUG AudioInputsView/AudioOutputsView
  // - parameters: map between target param IDs and MPLUG indices

private:
  PluginType mPlugin;
};

} // namespace mplug::xxx
```

### Optional: Support Utilities (`mplug_xxx_support.h`)

For targets with non-trivial conversion logic (e.g., Max/MSP bus flattening), factor utilities into a separate header. This makes them independently testable.

## Step 4: Update Root CMakeLists.txt

Add build option and conditional include in `CMakeLists.txt` (around lines 42-80, near the existing options):

```cmake
# In the Options section (~line 42-54)
option(MPLUG_BUILD_XXX "Build Xxx targets (requires ...)" OFF)

# After the options, add conditional include + validation (~line 56-80)
if(MPLUG_BUILD_XXX)
  if(NOT SUPPORTED_PLATFORM)
    message(FATAL_ERROR "MPLUG_BUILD_XXX is only supported on ...")
  endif()
  include(MPlugXxx)
endif()
```

**Always-on targets** (like CLI, Python) don't need an option -- they're included unconditionally in `MPlugPlugin.cmake` and skip gracefully if dependencies are missing.

## Step 5: Update MPlugPlugin.cmake (Orchestrator)

This is the critical integration point. Edit `cmake/MPlugPlugin.cmake`:

### 5a. Add include at top

```cmake
include(MPlugXxx)  # Add after existing includes (line ~12)
```

For opt-in targets, the include should be conditional or the function should early-return when disabled.

### 5b. Add parameter to mplug_add_plugin

If the target needs plugin-specific parameters (like `MAX_NAME` or `PYTHON_MODULE`), add them to `cmake_parse_arguments()` in the function signature.

### 5c. Add format call in the function body

Add the `mplug_add_xxx()` call following the established pattern (after existing formats, around line 278-291):

```cmake
  # Xxx target
  if(MPLUG_BUILD_XXX AND PLUG_XXX_ENABLED)
    mplug_add_xxx(${name_prefix}Xxx
      PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
      PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
      PLUGIN_ID "${PLUG_PLUGIN_ID}"
      VERSION "${PLUG_VERSION}"
      SOURCES ${PLUG_SOURCES}  # or ${GUI_SOURCES} if it supports editors
    )
    if(TARGET ${name_prefix}Xxx AND PLUG_LINK_LIBRARIES)
      target_link_libraries(${name_prefix}Xxx PRIVATE ${PLUG_LINK_LIBRARIES})
    endif()
  endif()
```

Notes:
- Always-on targets don't need the `MPLUG_BUILD_XXX` guard
- Headless targets use `${PLUG_SOURCES}`, GUI targets use `${GUI_SOURCES}`
- The `if(TARGET ...)` guard handles graceful skipping when dependencies are missing

### 5d. Add to RTSan loop

Add the target suffix to the RTSan standalone instrumentation loop (around line 295):

```cmake
  if(MPLUG_ENABLE_RTSAN_STANDALONE)
    foreach(suffix AUv2 Clap VST3 AAX App Cli Max Xxx)  # <-- add Xxx
      if(TARGET ${name_prefix}${suffix})
        mplug_enable_rtsan_standalone(${name_prefix}${suffix})
      endif()
    endforeach()
  endif()
```

## Step 6: Update MPlugDeploy.cmake (if applicable)

If the target has a system install location (plugin formats, Max externals), update `cmake/MPlugDeploy.cmake`:

1. Add deploy path cache variable:
   ```cmake
   set(MPLUG_XXX_DEPLOY_PATH "" CACHE PATH "Override default Xxx deployment path")
   ```

2. Add to `mplug_get_default_deploy_path()` -- add platform-specific default paths

3. Add to `mplug_get_deploy_path()` -- add override check

4. Call `mplug_deploy_plugin()` from the CMake module:
   ```cmake
   mplug_deploy_plugin(${target_name}
     FORMAT XXX
     BUNDLE_PATH "${bundle_path}"
     PLUGIN_NAME "${plugin_name}"
   )
   ```

## Step 7: Add to Examples

Update example `CMakeLists.txt` files to build the new target.

### Targets integrated via mplug_add_plugin()

If the target is wired into the orchestrator (Step 5), examples get it automatically. You may need to add per-plugin opt-out parameters (like `MAX_ENABLED`).

### Targets with separate calls (like WCLAP/MCP App)

Add a conditional block in each example's `CMakeLists.txt`:

```cmake
if(MPLUG_BUILD_XXX)
  include(MPlugXxx)
  mplug_add_xxx(${TargetName}Xxx
    PLUGIN_CLASS ${ClassName}
    PLUGIN_HEADER src/${header}.h
    SOURCES src/${header}.h src/${impl}.cpp
  )
endif()
```

Update these example CMakeLists.txt files:
- `examples/gain/CMakeLists.txt` -- the reference example (always update)
- `examples/synth/CMakeLists.txt` -- instrument example (for instrument support)
- Other examples as appropriate

## Step 8: Add Tests (if applicable)

If the target has non-trivial support logic (e.g., Max/MSP bus flattening, Python type conversion), add tests:

1. Create `tests/mplug_xxx_test.cpp` using Catch2
2. Add the file to `tests/CMakeLists.txt` in the test executable source list
3. Tests are auto-discovered via `catch_discover_tests()`

## Step 9: Build and Verify

```bash
# For always-on targets:
cmake --preset debug && cmake --build --preset debug --target MPlugGainXxx

# For opt-in targets:
cmake --preset debug -DMPLUG_BUILD_XXX=ON && cmake --build --preset debug --target MPlugGainXxx

# Run tests:
ctest --preset debug
```

Verify:
- Target compiles without warnings
- Plugin loads in the target environment (DAW, runtime, etc.)
- All examples build with the new target
- RTSan preset still builds: `cmake --preset rtsan -DMPLUG_BUILD_XXX=ON && cmake --build --preset rtsan`

## Step 10: Documentation

1. Add `docs/xxx.md` describing the target, build instructions, and usage
2. Update `README.md` feature list to mention the new target
3. Update `CLAUDE.md` if build instructions change

## Additional Resources

### Reference Files

- **`references/cmake-module-pattern.md`** -- Annotated CMake module anatomy with examples from MPlugCli (simple) and MPlugMax (complex)
- **`references/adapter-pattern.md`** -- Header-only template adapter pattern, entry point macro pattern, auto-generated entry points
- **`references/integration-checklist.md`** -- Quick-reference checklist of every file that changes
