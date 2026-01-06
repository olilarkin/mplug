# Windows Build Guide

This document covers building MPlug on Windows with MSVC.

## Prerequisites

- Visual Studio 2022 with C++ workload (including ARM64 build tools for cross-compilation)
- CMake 3.21+
- Git (for submodules)
- Rust toolchain (optional, for CLAP validator)

## Quick Start with Presets

The recommended way to build on Windows is using CMake presets:

```bash
# List available presets
cmake --list-presets

# Configure and build for x64 (most common)
cmake --preset windows-x64
cmake --build --preset windows-x64

# Configure and build for ARM64 native
cmake --preset windows-arm64
cmake --build --preset windows-arm64

# Configure and build ARM64EC (for x64 hosts on ARM64 Windows)
cmake --preset windows-arm64ec
cmake --build --preset windows-arm64ec
```

## Windows Architectures Explained

### Which architecture should I use?

| Your System | DAW Architecture | Recommended Preset |
|-------------|------------------|-------------------|
| Intel/AMD x64 | x64 | `windows-x64` |
| Intel/AMD x64 | x86 (32-bit) | `windows-x86` |
| ARM64 Windows | ARM64 native DAW | `windows-arm64` |
| ARM64 Windows | x64 DAW (emulated) | `windows-arm64ec` |

### Architecture Details

#### x64 (`windows-x64`)
- Standard 64-bit Intel/AMD builds
- Works on all 64-bit Windows systems
- Required for x64 DAW hosts on Intel/AMD machines
- VST3 bundle path: `Contents/x86_64-win/`

#### ARM64 (`windows-arm64`)
- Native ARM64 builds for best performance on ARM64 Windows
- Only works with ARM64-native DAW hosts
- Currently few DAWs have native ARM64 versions
- VST3 bundle path: `Contents/arm64-win/`

#### ARM64EC (`windows-arm64ec`)
- ARM64EC (Emulation Compatible) - a hybrid architecture
- Runs in x64 DAW hosts on ARM64 Windows
- Better performance than pure x64 emulation
- Uses native ARM64 instructions where possible
- Binary compatible with x64 code
- **Recommended for ARM64 Windows users with x64 DAWs**
- VST3 bundle path: `Contents/x86_64-win/` (same as x64)

#### x86 (`windows-x86`)
- Legacy 32-bit builds
- For older 32-bit DAW hosts
- VST3 bundle path: `Contents/x86-win/`

## Available Presets

### Debug Builds
| Preset | Description |
|--------|-------------|
| `windows-x64` | x64 Debug build |
| `windows-arm64` | ARM64 Debug build |
| `windows-arm64ec` | ARM64EC Debug build |
| `windows-x86` | x86 (32-bit) Debug build |

### Release Builds
| Preset | Description |
|--------|-------------|
| `windows-x64-release` | x64 Release build |
| `windows-arm64-release` | ARM64 Release build |
| `windows-arm64ec-release` | ARM64EC Release build |

## Manual Configuration

If you prefer not to use presets:

```bash
# x64
cmake -B build -G "Visual Studio 17 2022" -A x64

# ARM64
cmake -B build -G "Visual Studio 17 2022" -A ARM64

# ARM64EC
cmake -B build -G "Visual Studio 17 2022" -A ARM64EC

# x86 (32-bit)
cmake -B build -G "Visual Studio 17 2022" -A Win32

# Build
cmake --build build --config Debug
cmake --build build --config Release
```

## Cross-Compilation

Visual Studio 2022 supports cross-compilation for all architectures from any host:

```bash
# From x64 machine, build for ARM64
cmake --preset windows-arm64
cmake --build --preset windows-arm64

# From ARM64 machine, build for x64
cmake --preset windows-x64
cmake --build --preset windows-x64
```

Note: Cross-compiled executables (like standalone apps and validators) won't run on the build machine, but plugins can be tested on target systems.

## Build Options

| Option | Default | Description |
|--------|---------|-------------|
| `MPLUG_BUILD_VALIDATORS` | OFF (ON in presets) | Build plugin validators |
| `MPLUG_DEPLOY_PLUGINS` | OFF | Copy plugins to system folders after build |
| `MPLUG_DEPLOY_METHOD` | SYMLINK | Deployment method: SYMLINK or COPY |

## Plugin Deployment

When `MPLUG_DEPLOY_PLUGINS=ON`, plugins are copied to:

- **VST3**: `%LOCALAPPDATA%\Programs\Common\VST3`
- **CLAP**: `%LOCALAPPDATA%\Programs\Common\CLAP`

```bash
cmake --preset windows-x64 -DMPLUG_DEPLOY_PLUGINS=ON -DMPLUG_DEPLOY_METHOD=COPY
cmake --build --preset windows-x64
```

## Validators

All Windows presets enable validators by default.

### VST3 Validator

Always built. Uses the Steinberg VST3 SDK.

```bash
# Validate a single plugin
./build/windows-x64/tools/vstvalidator.exe "build/windows-x64/out/MPlugGain.vst3"

# Validate all VST3 plugins
for f in build/windows-x64/out/*.vst3; do ./build/windows-x64/tools/vstvalidator.exe "$f"; done
```

### CLAP Validator

Built automatically if Rust toolchain is detected.

```bash
# Install Rust from https://rustup.rs/
# Then reconfigure to detect it

./build/windows-x64/tools/clap-validator.exe validate "build/windows-x64/out/Debug/MPlugGainClap.clap"
```

## Building Multiple Architectures

To distribute plugins for all Windows users, build multiple architectures:

```bash
# Build x64 (for Intel/AMD users and ARM64EC fallback)
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release

# Build ARM64 (for native ARM64 DAWs)
cmake --preset windows-arm64-release
cmake --build --preset windows-arm64-release

# Optionally build ARM64EC (better perf for x64 DAWs on ARM64)
cmake --preset windows-arm64ec-release
cmake --build --preset windows-arm64ec-release
```

## VST3 Bundle Structure

VST3 plugins use a bundle structure with architecture-specific folders:

```
MPlugGain.vst3/
  Contents/
    x86_64-win/          # x64 and ARM64EC binaries
      MPlugGain.vst3
    arm64-win/           # Native ARM64 binaries
      MPlugGain.vst3
    x86-win/             # 32-bit binaries
      MPlugGain.vst3
    Resources/
```

A single bundle can contain multiple architectures. DAW hosts automatically load the correct binary.

## Troubleshooting

### "LoadLibraryW failed" when validating
The plugin architecture doesn't match the validator. Ensure both are built for the same architecture.

### ARM64EC build fails
Ensure Visual Studio 2022 with ARM64 build tools is installed. ARM64EC requires VS 2022 17.0 or later.

### Symlink deployment fails
Windows symlinks require either Developer Mode enabled or Administrator privileges. Use `-DMPLUG_DEPLOY_METHOD=COPY` as an alternative.

### Plugin doesn't load in DAW
Check architecture compatibility:
- x64 DAW on Intel/AMD → needs x64 plugin
- x64 DAW on ARM64 → needs x64 or ARM64EC plugin
- ARM64 DAW → needs ARM64 plugin
