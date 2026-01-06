# MPlug AUv3 Host App

This directory contains the SwiftUI source files for AUv3 host applications. The Xcode project is generated automatically by CMake.

## Building

AUv3 targets are built using the Xcode generator:

```bash
# Configure with Xcode generator and AUv3 enabled
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON

# For device builds (iOS/visionOS), add your Apple Developer Team ID
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON -DMPLUG_AUV3_TEAM_ID="YOUR_TEAM_ID"

# Build for different platforms using xcodebuild
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=macOS' build
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=iOS' build
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=iOS Simulator' build
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=visionOS Simulator' build
```

## Output

Each platform builds to a separate directory:

```
build-xcode/out/
├── Debug/                              # macOS
│   └── MPlugGain AUv3.app/
├── Debug-iphoneos/                     # iOS device
│   └── MPlugGain AUv3.app/
├── Debug-iphonesimulator/              # iOS Simulator
│   └── MPlugGain AUv3.app/
└── Debug-xrsimulator/                  # visionOS Simulator
    └── MPlugGain AUv3.app/
```

App bundle structure (iOS/visionOS):
```
MPlugGain AUv3.app/
├── Frameworks/
│   └── MPlugGainAU.framework/          # Embedded framework
├── PlugIns/
│   └── MPlugGainAUv3.appex/            # Embedded extension
│       └── Frameworks/
│           └── MPlugGainAU.framework/  # Extension's copy
├── MPlugGain AUv3                      # Executable
├── Info.plist
└── embedded.mobileprovision            # (device builds only)
```

## CMake Integration

The `mplug_add_auv3()` function creates three targets:

1. `${name}Framework` - Framework containing plugin DSP code
2. `${name}Extension` - App extension (.appex) referencing the framework
3. `${name}App` - SwiftUI host app embedding both

### Parameters

| Parameter | Required | Description |
|-----------|----------|-------------|
| `PLUGIN_CLASS` | Yes | C++ plugin class name |
| `PLUGIN_HEADER` | Yes | Path to plugin header file |
| `IDENTIFIER` | Yes | Bundle identifier base (e.g., `com.mplug.gain`) |
| `SUBTYPE` | Yes | 4-character AU subtype code |
| `MANUFACTURER` | No | 4-character manufacturer code (default: `MPlg`) |
| `TYPE` | No | AU type: `aufx`, `aumu`, `aumf`, `augn` (default: `aufx`) |
| `VERSION` | No | Version string (default: `1.0.0`) |
| `DESCRIPTION` | No | Plugin description |
| `TEAM_ID` | No | Apple Developer Team ID for code signing |
| `SOURCES` | No | Additional source files |

### Global Variables

| Variable | Description |
|----------|-------------|
| `MPLUG_BUILD_AUV3` | Enable AUv3 builds (requires Xcode generator) |
| `MPLUG_AUV3_TEAM_ID` | Default Team ID for all AUv3 targets |

## Source Files

| File | Description |
|------|-------------|
| `AUv3HostApp.swift.in` | CMake template for app entry point |
| `ContentView.swift` | Main SwiftUI view |
| `Model/AudioUnitHostModel.swift` | AU loading and audio engine |
| `Model/AudioUnitViewModel.swift` | View state |
| `Common/TypeAliases.swift` | Platform abstractions |
| `Common/Audio/SimplePlayEngine.swift.in` | AVAudioEngine wrapper (template) |
| `Common/MIDI/MIDIManager.swift` | CoreMIDI input |
| `Common/UI/ViewControllerRepresentable.swift` | SwiftUI bridge for AU views |

## Platform Support

Multi-platform builds from a single Xcode project:

| Platform | Minimum Version | Status |
|----------|-----------------|--------|
| macOS | 15.0 | Supported |
| iOS | 18.0 | Supported |
| iOS Simulator | 18.0 | Supported |
| visionOS | 2.0 | Supported |
| visionOS Simulator | 2.0 | Supported |

### Code Signing

- **Simulator builds**: No signing required (ad-hoc)
- **macOS builds**: No signing required for development
- **iOS/visionOS device builds**: Requires `MPLUG_AUV3_TEAM_ID`

To find your Team ID:
1. Open Xcode Preferences → Accounts
2. Select your team and click "View Details"
3. Or check `DEVELOPMENT_TEAM` in any existing project's build settings

### Deploying to Device

```bash
# Install ios-deploy
brew install ios-deploy

# Deploy to connected iOS device
ios-deploy --bundle "build-xcode/out/Debug-iphoneos/MPlugGain AUv3.app"
```

## In-Process Loading

The AUv3 host app uses in-process loading for lower latency:

1. The app imports the framework directly (`import MPlugGainAU`)
2. On launch, `AUAudioUnit.registerSubclass()` registers the AU class
3. When instantiating, the AU runs in the app's process (no XPC)

This is configured automatically via the `SimplePlayEngine.swift.in` template.
