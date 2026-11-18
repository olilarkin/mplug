# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

MPLUG is a modern audio plugin framework inspired by iPlug2, targeting C++20 and modern CMake. The framework supports multiple plugin formats: CLAP, VST3, AudioUnit v2, AudioUnit v3 (app extension), and WCLAP (WebAssembly). Currently focused on headless plugins with hooks for UI framework integration.

## Build Commands

```bash
# Configure and build (uses Ninja + ccache)
cmake --preset debug && cmake --build --preset debug
cmake --preset release && cmake --build --preset release

# Build a specific plugin target (faster iteration)
cmake --build --preset debug --target MPlugGain

# Run tests
ctest --preset debug

# Sanitizer builds
cmake --preset asan && cmake --build --preset asan                        # Address Sanitizer
cmake --preset tsan && cmake --build --preset tsan                        # Thread Sanitizer
cmake --preset rtsan && cmake --build --preset rtsan                      # Real-Time Sanitizer (compiler)
cmake --preset rtsan-standalone && cmake --build --preset rtsan-standalone # Real-Time Sanitizer (standalone library)

# AUv3 builds (requires Xcode generator)
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON -DMPLUG_AUV3_TEAM_ID="YOUR_TEAM_ID"  # For device builds

# Build AUv3 for different platforms
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=macOS' build
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=iOS' build
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=iOS Simulator' build

# Format code
clang-format -i <files>
```

## Architecture

```
include/mplug/          # Public API headers
src/
  formats/              # Plugin format implementations
    audiounit/          # AudioUnit v2 (.mm for Objective-C++)
    auv3/               # AudioUnit v3 app extension
    clap/               # CLAP format
    vst3/               # VST3 format
    app/                # Standalone application
    cli/                # Command-line interface
  platform/             # Platform-specific implementations
    *_mac.mm            # macOS/iOS (Objective-C++)
    *_win.cpp           # Windows
tests/                  # Catch2 test files
modules/                # Git submodules (SDKs and dependencies)
examples/
  gain/                 # Gain effect example
  synth/                # Synthesizer example
```

## Dependencies (Git Submodules)

- **catch2**: Unit testing
- **benchmark**: Performance benchmarking (Google Benchmark)
- **clap**, **clap-helpers**: CLAP plugin SDK
- **vst3sdk**: Steinberg VST3 SDK
- **audiounitsdk**: Apple AudioUnit SDK
- **libremidi**: MIDI handling
- **rtsan-libs-cmake**: Standalone RTSan library (pre-built binaries)

## Target Platforms

- **macOS 15+** - Primary development platform
- **iOS 18+** - Shares implementation with macOS (AUv3 format)
- **visionOS 2+** - Shares implementation with macOS/iOS (AUv3 format)
- **Windows** - MSVC toolchain
- **Linux** - ALSA audio backend
- **WebAssembly** - Via Emscripten for WCLAP format

## Design Principles

- **Pimpl idiom** for cross-platform abstractions
- **macOS and iOS share implementations** where possible
- **RTSAN testing** for real-time safety (critical for audio)
- **Modern Objective-C** with ARC-first approach
- **No abbreviations** in naming - use full descriptive names
- **Atomic testing** - test individual components in isolation
- **Library builds** - offer both DLL and static builds to speed up build times

## Code Style

- C++20 standard
- 2-space indentation, no tabs
- Allman brace style (braces on new lines)
- Pointers attach to type: `int* pointer`
- 200 character line limit
- Run `clang-format` before committing
- mPrefix members pPointers sStatics.

### C++20 Features

The framework uses these C++20 features throughout -- prefer them over older alternatives:

- **Concepts and requires clauses** - `Plugin`, `Voice`, `MidiCapablePlugin` concepts define the plugin API contract; `if constexpr (requires { ... })` for compile-time feature detection of optional plugin methods
- **Designated initializers** - `ParameterInfo{.name = "Gain", .defaultValue = 0.5, ...}` is the standard pattern for declaring parameters
- **`std::span`** - used for audio buffer and MIDI event views instead of raw pointer + size pairs
- **`std::string::starts_with`/`ends_with`** - preferred over manual substring comparisons
- **`std::format`** - parameter display strings for every format go through `formatParameterValue()` in `include/mplug/mplug_parameter_format.h` (`std::format_to_n` into a `std::span<char>`, no allocation); don't add per-adapter `snprintf` formatting. Web UIs mirror its rules from generated data rather than re-deriving them

## Branching Strategy

- **Feature branches**: `feature/<name>` - for new functionality
- **Bug fix branches**: `fix/<name>` - for bug fixes
- Branch from `main`, merge back via pull request

## Commit Guidelines

- **Atomic commits**: Each commit should represent one logical change
- **Compilable**: Every commit must compile and pass tests
- **Tell a story**: Commits should read as a narrative of the work done
- **Small and focused**: Prefer multiple small commits over one large commit
- Do not include Claude co-author attribution in commit messages

## Significant Learnings

- **Greenfield project**: No backward compatibility required. Don't add compatibility layers, detection traits, or fallback code. Just implement the clean API and update all existing code to use it.

- **AudioUnit subtype IDs**: Before choosing an AU_SUBTYPE for a new plugin, scan the system with `auval -a` to avoid conflicts with existing plugins (e.g., "dist" conflicts with Apple's built-in AUDistortion). Use unique 4-character codes.

- **AUv2 vs AUv3 testing on macOS**: During development, consider using different AU_SUBTYPE values for AUv2 and AUv3 builds so both can be registered and tested independently on macOS. The system uses the subtype as part of the unique identifier, so identical subtypes will conflict.

## Real-Time Safety Testing (RTSan)

MPLUG has two complementary approaches for detecting real-time safety violations (malloc, mutex, I/O, etc. on the audio thread):

**Compiler RTSan** (`rtsan` preset) uses `-fsanitize=realtime` to instrument all code at compile time. Every function call is checked automatically. Requires Clang 18+ with RTSan support. Best for development builds where you control the compiler.

**Standalone RTSan** (`rtsan-standalone` preset) links pre-built RTSan binaries into plugin targets via the `rtsan-libs-cmake` submodule. Only the format adapter process callbacks are marked as real-time contexts (via `MPLUG_RTSAN_SCOPED_REALTIME()`). Works with any compiler and -- critically -- when plugins are loaded inside DAWs, since the RTSan runtime is embedded in the plugin binary.

| | Compiler RTSan | Standalone RTSan |
|---|---|---|
| Preset | `rtsan` | `rtsan-standalone` |
| Instrumentation | Automatic (all code) | Manual (process callbacks) |
| Compiler requirement | Clang 18+ | Any |
| Works in DAWs | No | Yes |
| CMake option | N/A | `MPLUG_ENABLE_RTSAN_STANDALONE=ON` |

The convenience header `include/mplug/mplug_rtsan.h` provides macros that compile to no-ops when standalone RTSan is not enabled:
- `MPLUG_RTSAN_INIT()` -- called once in each adapter constructor
- `MPLUG_RTSAN_SCOPED_REALTIME()` -- marks the current scope as a real-time context

## UI Screenshots

**IMPORTANT**: When iterating on UI concerns, NEVER use the operating system screenshot functionality. Always use the built-in app screenshot capability via the `/screenshot` skill.

The app screenshot feature:
- Captures only the content view (no window chrome)
- Produces small JPEG files optimized for fast upload/analysis
- Scales to 50% for efficiency

Example usage:
```bash
# Capture a screenshot of MPlug Gain
"/Users/oli/Dev/MyPlug/build/debug/out/MPlug Gain.app/Contents/MacOS/MPlug Gain" --screenshot=/tmp/screenshot.jpg

# For WebView UIs, use longer delay
"/Users/oli/Dev/MyPlug/build/debug/out/MPlug Synth.app/Contents/MacOS/MPlug Synth" --screenshot=/tmp/screenshot.jpg --screenshot-delay=1000
```

See `.claude/skills/screenshot/` for full documentation.

## Plugin Validation

Use the validation skills to test plugins for compatibility and correctness:

| Format | Validator | Skill |
|--------|-----------|-------|
| VST3 | Steinberg validator | `.claude/skills/validate-vst3/` |
| VST3 | pluginval | `.claude/skills/validate-pluginval/` |
| AudioUnit | auval | `.claude/skills/validate-audiounit/` |
| AudioUnit | pluginval | `.claude/skills/validate-pluginval/` |
| CLAP | clap-validator | `.claude/skills/validate-clap/` |
| VST3 UI | EditorHost | `.claude/skills/validate-vst3-editorhost/` |
| All formats | RTSan | `.claude/skills/rtsan/` |
| All formats | DAW debugging | `.claude/skills/debug-daw/` |

**Recommended validation strategy:**
- VST3: Run both Steinberg validator and pluginval
- AudioUnit: Run both auval and pluginval
- CLAP: Run clap-validator (pluginval does not support CLAP)

**Note:** pluginval may crash on multi-bus VST3 plugins. If this happens, use the official Steinberg validator instead.

## AAX SDK in CI

The AAX SDK is proprietary (Avid) and cannot be committed to a public repo. CI builds decode the SDK from base64-encoded GitHub Actions secrets at build time.

**How it works:** The minimal SDK (~346KB base64) is split into 45KB chunks stored as secrets `AAX_SDK_B64_1` through `AAX_SDK_B64_N`. The CI workflow concatenates all parts, base64-decodes, and extracts the xz tarball into `AAX/aax-sdk-2-9-0/`. Without secrets, AAX steps are silently skipped.

**Setup (one-time):**
```bash
# 1. Encode the SDK into base64 chunks
./scripts/encode-aax-sdk.sh

# 2. Upload each chunk as a GitHub secret
gh secret set AAX_SDK_B64_1 < aax_sdk_part_1.b64
gh secret set AAX_SDK_B64_2 < aax_sdk_part_2.b64
# ... for each part (script prints exact commands)

# 3. Clean up local files
rm aax_sdk_part_*.b64
```

**Re-encoding after SDK updates:** If the AAX SDK version changes or the minimal file list changes, re-run the encode script and update the secrets. The workflow supports up to 20 chunks; unused slots are harmless.

**Which CI jobs build AAX:** macOS Debug (T1), Windows x64 (T1), macOS Release (T2), Windows x64 Release (T2). Linux and other platforms skip AAX (not supported by Avid).

## DAW Testing

To test plugins in DAWs (Reaper, Logic, Ableton, etc.), use the deploy skill to symlink built plugins to system plugin directories.

See `.claude/skills/deploy/` for full documentation.

## MCP Apps

MCP Apps are plugin UIs that run in Claude Desktop. They are built from WCLAP plugins.

### Building MCP Apps

```bash
# Configure WCLAP + MCP App builds (requires Emscripten)
source ~/Dev/MyWeb/emsdk/emsdk_env.sh
emcmake cmake -B build/wasm -DMPLUG_BUILD_WCLAP=ON -DMPLUG_BUILD_MCP_APP=ON

# Build a specific MCP App
cmake --build build/wasm --target MPlugChat303V2McpApp

# Install dependencies and build for production
cd build/wasm/out/mcp_app/<AppName>.mcp-app
npm install
npm run build
```

### Deploying to Claude Desktop

MCP Apps are deployed via symlinks in the `mcp-apps/` directory to ensure stable paths:

```bash
# Create symlink (already gitignored)
ln -sfn build/wasm/out/mcp_app/<AppName>.mcp-app mcp-apps/<AppName>
```

Add to Claude Desktop config (`~/Library/Application Support/Claude/claude_desktop_config.json`):

```json
{
  "mcpServers": {
    "AppName": {
      "command": "node",
      "args": [
        "/Users/oli/Dev/MyPlug/mcp-apps/<AppName>/dist/index.js",
        "--stdio"
      ]
    }
  }
}
```

**IMPORTANT**: Always use `build/wasm` as the build directory for WCLAP/MCP builds to keep symlinks working.
