# AudioUnit v3 (AUv3) Format

MPlug supports AudioUnit v3 as app extensions with multi-platform support for macOS, iOS, and visionOS.

## Overview

AUv3 plugins are distributed as app extensions (.appex) embedded within a host application. MPlug generates three targets per plugin:

1. **Framework** (`*AU.framework`) - Contains the plugin DSP code
2. **Extension** (`*.appex`) - App extension that references the framework
3. **App** (`* AUv3.app`) - SwiftUI host app embedding both

## Building

### Requirements

- Xcode generator (required for Swift and app extension support)
- macOS with Xcode 16+ installed
- Apple Developer account (for device builds)

### Configuration

```bash
# Basic build (simulator/macOS only)
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON

# With code signing for device builds
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON -DMPLUG_AUV3_TEAM_ID="YOUR_TEAM_ID"
```

### Building for Different Platforms

```bash
# macOS
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App \
  -destination 'generic/platform=macOS' build

# iOS Device (requires TEAM_ID)
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App \
  -destination 'generic/platform=iOS' build

# iOS Simulator
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App \
  -destination 'generic/platform=iOS Simulator' build

# visionOS Simulator
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App \
  -destination 'generic/platform=visionOS Simulator' build
```

## Output Structure

Each platform builds to a separate directory:

```
build-xcode/out/
├── Debug/                    # macOS
├── Debug-iphoneos/           # iOS device
├── Debug-iphonesimulator/    # iOS Simulator
├── Debug-xros/               # visionOS device
└── Debug-xrsimulator/        # visionOS Simulator
```

## CMake Integration

### Using mplug_add_plugin()

When `MPLUG_BUILD_AUV3=ON`, `mplug_add_plugin()` automatically creates AUv3 targets:

```cmake
mplug_add_plugin(MPlugGain
  PLUGIN_CLASS MPlugGain
  PLUGIN_HEADER src/mplug_gain.h
  PLUGIN_ID "com.mplug.gain"
  AU_SUBTYPE "gain"
  AUV3_SUBTYPE "gai3"  # Optional: different subtype for AUv3 (defaults to AU_SUBTYPE)
  # ... other options
)
# Creates: MPlugGainAUv3Framework, MPlugGainAUv3Extension, MPlugGainAUv3App
```

> **Tip**: Use a different `AUV3_SUBTYPE` during development to test AUv2 and AUv3 independently on macOS. The system uses the subtype as part of the unique identifier, so identical subtypes will conflict.

### Direct mplug_add_auv3()

For more control, use `mplug_add_auv3()` directly:

```cmake
include(MPlugAUv3)

mplug_add_auv3(MPlugGainAUv3
  PLUGIN_CLASS MPlugGain
  PLUGIN_HEADER src/mplug_gain.h
  IDENTIFIER "com.mplug.gain"
  SUBTYPE "gain"
  MANUFACTURER "MPlg"
  TYPE "aufx"
  VERSION "1.0.0"
  DESCRIPTION "A simple gain plugin"
  TEAM_ID "YOUR_TEAM_ID"  # Optional
  SOURCES
    src/mplug_gain.cpp
)
```

### Parameters

| Parameter | Required | Description |
|-----------|----------|-------------|
| `PLUGIN_CLASS` | Yes | C++ plugin class name |
| `PLUGIN_HEADER` | Yes | Path to plugin header file |
| `IDENTIFIER` | Yes | Bundle identifier base (e.g., `com.mplug.gain`) |
| `SUBTYPE` | Yes | 4-character AU subtype code |
| `MANUFACTURER` | No | 4-character manufacturer code (default: `MPlg`) |
| `TYPE` | No | AU type code (default: `aufx`) |
| `VERSION` | No | Version string (default: `1.0.0`) |
| `DESCRIPTION` | No | Plugin description |
| `TEAM_ID` | No | Apple Developer Team ID |
| `SOURCES` | No | Additional source files |

### AU Type Codes

| Code | Tag | Description |
|------|-----|-------------|
| `aufx` | Effect | Audio effect (default) |
| `aumu` | Instrument | Software instrument/synthesizer |
| `aumf` | MIDI Processor | MIDI effect |
| `augn` | Generator | Audio generator (no audio input) |

## Architecture

### In-Process Loading

The host app uses in-process AU loading for lower latency:

1. App imports the framework directly (`import MPlugGainAU`)
2. On launch, calls `AUAudioUnit.registerSubclass()` to register the AU class
3. When instantiating, the AU runs in the app's process (no XPC overhead)

This is configured automatically via `SimplePlayEngine.swift.in`.

### Bundle Identifiers

Bundle identifiers follow this pattern:
- App: `com.mplug.gain.app`
- Framework: `com.mplug.gain.framework`
- Extension: `com.mplug.gain.app.auv3` (must be prefixed with app ID)

### Code Signing

| Platform | Signing Required |
|----------|------------------|
| macOS | No (for development) |
| iOS Simulator | No (ad-hoc) |
| visionOS Simulator | No (ad-hoc) |
| iOS Device | Yes (TEAM_ID required) |
| visionOS Device | Yes (TEAM_ID required) |

## Platform-Specific Notes

### Multi-Platform Targets

All three targets (Framework, Extension, App) are configured as multi-platform with:
- `SUPPORTED_PLATFORMS`: macosx, iphoneos, iphonesimulator, xros, xrsimulator
- SDK-conditional linker flags to avoid macOS-only frameworks on iOS/visionOS

### Framework Linking

CMake's Xcode generator automatically adds AppKit/Cocoa for Objective-C++ targets. MPlug uses SDK-conditional `OTHER_LDFLAGS` to override this:

```cmake
set_target_properties(${TARGET} PROPERTIES
  XCODE_LINK_BUILD_PHASE_MODE NONE
  "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=macosx*]" "... -framework AppKit -framework Cocoa"
  "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphoneos*]" "..."
  "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphonesimulator*]" "..."
)
```

## Deployment

### macOS

The host app can be run directly from the build output. The embedded AUv3 extension will be available to other AU hosts once the app has been launched at least once.

### iOS Device

```bash
# Install ios-deploy
brew install ios-deploy

# Deploy to connected device
ios-deploy --bundle "build-xcode/out/Debug-iphoneos/MPlugGain AUv3.app"
```

### iOS Simulator

```bash
# Boot a simulator
xcrun simctl boot "iPhone 16 Pro"

# Install the app
xcrun simctl install booted "build-xcode/out/Debug-iphonesimulator/MPlugGain AUv3.app"

# Launch the app
xcrun simctl launch booted com.mplug.gain.app
```

## Validation

AUv3 extensions can be validated using `auval` after the host app has been launched:

```bash
# List registered AUs
auval -a

# Validate specific AU
auval -v aufx gain MPlg
```

Note: The host app must be launched at least once to register the AU with the system.

## Troubleshooting

### "Framework not found AppKit" on iOS

This occurs when CMake adds macOS-only frameworks. Ensure the project was generated with the latest MPlugAUv3.cmake which uses SDK-conditional linking.

### AU not appearing in host apps

1. Launch the MPlug host app at least once
2. Wait a few seconds for registration
3. Check `auval -a` to verify registration
4. Try killing `AudioComponentRegistrar`: `killall -9 AudioComponentRegistrar`

### Subtype conflicts

Before choosing an `AU_SUBTYPE`, scan the system with `auval -a` to avoid conflicts with existing plugins (e.g., "dist" conflicts with Apple's built-in AUDistortion). Use unique 4-character codes.

### Code signing errors on device

1. Ensure `MPLUG_AUV3_TEAM_ID` is set correctly
2. Regenerate the Xcode project after setting TEAM_ID
3. Verify your Apple Developer account is active

### Headers not found in framework

If Swift code can't import the framework module, ensure the project was regenerated after any CMake changes. Headers are copied using `MACOSX_PACKAGE_LOCATION` which requires a clean regeneration.
