# Integration Checklist

Quick-reference of every file that changes when adding a new target. Use this to verify you haven't missed anything.

## Files to Create

| File | Purpose | When needed |
|------|---------|-------------|
| `cmake/MPlugXxx.cmake` | CMake module with `mplug_add_xxx()` | Always |
| `src/formats/xxx/mplug_xxx_adapter.h` | Template adapter class | Always |
| `src/formats/xxx/mplug_xxx_main.h` | Entry point macro (`MPLUG_XXX()`) | Always |
| `src/formats/xxx/mplug_xxx_factory.h` | Factory/registration code | Plugin formats with factory patterns |
| `src/formats/xxx/mplug_xxx_support.h` | Testable utility functions | Complex conversion/mapping logic |
| `cmake/templates/Xxx-Info.plist.in` | macOS bundle plist template | macOS bundles (.component, .clap, .mxo, .app) |
| `tests/mplug_xxx_test.cpp` | Unit tests (Catch2) | When support utilities exist |
| `docs/xxx.md` | User-facing documentation | Always |

## Files to Modify

### Build System

| File | Change | Line reference |
|------|--------|---------------|
| `CMakeLists.txt` | Add `option(MPLUG_BUILD_XXX ...)` | After line ~54 (options block) |
| `CMakeLists.txt` | Add conditional `include(MPlugXxx)` + platform validation | After line ~70 (conditional includes) |
| `cmake/MPlugPlugin.cmake` | Add `include(MPlugXxx)` | After line ~12 (includes block) |
| `cmake/MPlugPlugin.cmake` | Add new params to `cmake_parse_arguments()` if needed | Line ~61-64 |
| `cmake/MPlugPlugin.cmake` | Add `mplug_add_xxx()` call | After line ~291 (format calls block) |
| `cmake/MPlugPlugin.cmake` | Add suffix to RTSan loop | Line ~295 (foreach suffix list) |
| `cmake/MPlugDeploy.cmake` | Add `MPLUG_XXX_DEPLOY_PATH` cache var | After line ~25 |
| `cmake/MPlugDeploy.cmake` | Add to `mplug_get_default_deploy_path()` | After line ~44 |
| `cmake/MPlugDeploy.cmake` | Add to `mplug_get_deploy_path()` | After line ~104 |

### Examples

| File | Change |
|------|--------|
| `examples/gain/CMakeLists.txt` | Add target (or verify automatic via orchestrator) |
| `examples/synth/CMakeLists.txt` | Add target (tests instrument support) |
| Other `examples/*/CMakeLists.txt` | Add as appropriate |

### Tests

| File | Change | When needed |
|------|--------|-------------|
| `tests/CMakeLists.txt` | Add test source file to executable | When test file created |

### Documentation

| File | Change |
|------|--------|
| `README.md` | Add format to feature/target list |
| `docs/xxx.md` | Create: build instructions, usage, platform notes |

## Verification Commands

```bash
# 1. Build the new target (opt-in)
cmake --preset debug -DMPLUG_BUILD_XXX=ON
cmake --build --preset debug --target MPlugGainXxx

# 2. Build all examples
cmake --build --preset debug

# 3. Run tests
ctest --preset debug

# 4. RTSan build (if audio processing target)
cmake --preset rtsan -DMPLUG_BUILD_XXX=ON
cmake --build --preset rtsan

# 5. Check that other presets still work
cmake --preset release -DMPLUG_BUILD_XXX=ON
cmake --build --preset release
```

## Target Naming Convention

Targets follow the pattern `{PluginName}{FormatSuffix}`:

| Format | Suffix | Example target |
|--------|--------|---------------|
| AudioUnit v2 | `AUv2` | `MPlugGainAUv2` |
| AudioUnit v3 | `AUv3` | `MPlugGainAUv3` |
| CLAP | `Clap` | `MPlugGainClap` |
| VST3 | `VST3` | `MPlugGainVST3` |
| AAX | `AAX` | `MPlugGainAAX` |
| Standalone App | `App` | `MPlugGainApp` |
| CLI | `Cli` | `MPlugGainCli` |
| Python | `Python` | `MPlugGainPython` |
| Max/MSP | `Max` | `MPlugGainMax` |
| WCLAP | `WClap` | `MPlugGainWClap` |
| MCP App | `McpApp` | `MPlugGainMcpApp` |

Choose a suffix that is short, clear, and matches the format name.

## Output Directory Convention

| Category | Output directory |
|----------|-----------------|
| Plugin bundles | `${CMAKE_BINARY_DIR}/out/` (macOS bundles go here) |
| CLI executables | `${CMAKE_BINARY_DIR}/out/` |
| Python modules | `${CMAKE_BINARY_DIR}/out/python/` |
| Max externals | `${CMAKE_BINARY_DIR}/out/max/` |
| WCLAP modules | `${CMAKE_BINARY_DIR}/out/wclap/` |
| MCP Apps | `${CMAKE_BINARY_DIR}/out/mcp_app/` |
