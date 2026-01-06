# MPlug Architecture & Technical Notes

This document captures key architectural decisions, implementation patterns, and learnings from developing the MPlug audio plugin framework.

## Plugin Format Adapters

### VST3 Adapter (`src/formats/vst3/mplug_vst3_adapter.h`)

**Pattern**: Uses Steinberg's `SingleComponentEffect` base class, which combines the processor and controller into one component. This simplifies the architecture compared to the split processor/controller model.

**Key Implementation Details**:

1. **Bus Arrangement Negotiation** (`setBusArrangements`):
   - Host proposes speaker arrangements for each bus
   - Adapter validates against plugin's declared configuration
   - For fixed buses: reject if channel count doesn't match exactly
   - For flexible buses: accept any count from 1 to declared maximum
   - Returns `kResultFalse` to reject incompatible arrangements

2. **FUID Generation**:
   - Plugin IDs are generated deterministically from the plugin ID string using MD5 hash
   - Ensures consistent IDs across builds without manual UUID management
   ```cmake
   string(MD5 PLUGIN_HASH "${VST3_PLUGIN_ID}")
   # Split into 4 x 8-char hex segments for FUID
   ```

3. **SDK Sources Required**:
   - `vstsinglecomponenteffect.cpp` already includes `vsteditcontroller.cpp` - don't add both (causes duplicate symbols)
   - `updatehandler.cpp` must be included for linking
   - Always define `RELEASE=1` to avoid VST3 SDK's debug infrastructure

4. **Entry Points**:
   - macOS requires `InitModule()` and `DeinitModule()` stubs
   - Auto-generated in CMake via `file(WRITE ...)`

### CLAP Adapter (`src/formats/clap/mplug_clap_adapter.h`)

**Pattern**: Uses `clap::helpers::Plugin` base class from clap-helpers library.

**Key Differences from VST3**:
- No explicit bus arrangement negotiation - host provides buffers directly
- Channel counts determined per-process-call from `clap_process` struct
- Simpler lifecycle: `activate`/`deactivate` vs VST3's `initialize`/`setActive`

### AudioUnit v2 Adapter (`src/formats/audiounit/mplug_audiounit_adapter.h`)

**Pattern**: Direct implementation of AudioUnit C API callbacks wrapped in a C++ template class.

See also: [audiounit-v2.md](audiounit-v2.md)

### AudioUnit v3 Adapter (`src/formats/auv3/`)

**Pattern**: App extension architecture with Objective-C++ base classes and CMake-generated Swift host app.

**Key Implementation Details**:

1. **Multi-Platform Support**:
   - Single Xcode project builds for macOS, iOS, and visionOS
   - SDK-conditional linker flags handle platform-specific frameworks
   - `XCODE_LINK_BUILD_PHASE_MODE NONE` prevents CMake auto-linking macOS frameworks

2. **In-Process Loading**:
   - Host app imports framework directly (`import MPlugGainAU`)
   - `AUAudioUnit.registerSubclass()` called at launch
   - AU runs in app's process (no XPC overhead)

3. **Bundle Structure**:
   - Framework: Contains plugin DSP code
   - Extension: App extension referencing framework
   - App: SwiftUI host embedding both

4. **Code Signing**:
   - `MPLUG_AUV3_TEAM_ID` enables automatic signing
   - Required for iOS/visionOS device builds

See also: [audiounit-v3.md](audiounit-v3.md)

**Key Implementation Details**:

1. **Channel Configuration Reporting** (`kAudioUnitProperty_SupportedNumChannels`):
   - Fixed plugins: report exact channel counts as `AUChannelInfo`
   - Flexible plugins: report `{-1, -2}` meaning "any count, input must equal output"

2. **Stream Format Handling**:
   - Host sets format via `kAudioUnitProperty_StreamFormat`
   - For flexible plugins: accept and store any channel count
   - For fixed plugins: reject mismatched channel counts with `kAudioUnitErr_FormatNotSupported`

3. **Render Callback vs Connection**:
   - Supports both `SetRenderCallback` and `MakeConnection` for input
   - Only one can be active at a time - setting one clears the other

## Flexible Channel Support

### Design Philosophy

Plugins can support either:
1. **Fixed I/O**: Exact channel counts that cannot change (e.g., mono-to-stereo)
2. **Flexible I/O**: Adapts to host's track configuration (e.g., gain plugin works in mono, stereo, or surround)

### Implementation

**Plugin Declaration**:
```cpp
static constexpr mplug::BusInfo inputBusInfo(std::size_t) {
  return {"Input", 2, mplug::BusType::Main, mplug::BusFlags::FlexibleChannels};
}
```

The `channelCount` (2) becomes the **maximum** supported. The adapter accepts 1 to max channels.

**Plugin Runtime**:
```cpp
void process(AudioInputsView inputs, AudioOutputsView outputs) noexcept {
  // Query actual channel count - may be less than declared max
  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch) {
    // Process each channel
  }
}
```

### Buffer Allocation Strategy (iPlug2-style)

**Problem**: Plugin code must never access invalid memory, even if host provides fewer channels than plugin expects.

**Solution**: Pre-allocate buffers for maximum configuration, use scratch buffers for missing channels.

```cpp
// In constructor - allocate for max
mInputChannelPointers.resize(totalInputChannels<PluginType>());
mOutputChannelPointers.resize(totalOutputChannels<PluginType>());

// In setActive/activate - allocate scratch buffers
mSilenceBuffer.resize(maxChannels * maxSamples, 0.0f);  // For missing inputs
mDiscardBuffer.resize(maxChannels * maxSamples, 0.0f);  // For missing outputs
```

**In process()**:
- Fixed buses: Always provide declared channel count (use scratch for missing)
- Flexible buses: Provide only actual host channels (plugin adapts)

## Asymmetric I/O Handling

### Problem Cases

1. **Mono-to-Stereo** (MPlugMonoToStereo): 1 input channel, 2 output channels
2. **Sidechain Compressor**: Main stereo + sidechain stereo inputs, stereo output

### Solution

Track active channels per bus separately:
```cpp
std::vector<int> mActiveInputChannels;   // Per input bus
std::vector<int> mActiveOutputChannels;  // Per output bus
```

In `setBusArrangements()`:
- Validate each bus independently
- Non-optional buses cannot have 0 channels
- Optional buses (like sidechain) can be inactive

In `process()`:
- Build channel pointer arrays based on active counts
- Use silence buffer for inactive input channels
- Use discard buffer for inactive output channels

## CMake Build System

### Auto-Generated Entry Points

All plugin formats use CMake-generated entry point files:
```cmake
set(ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_entry.cpp")
file(WRITE "${ENTRY_FILE}"
"// Auto-generated entry point
#include \"${PLUGIN_HEADER}\"
#include \"mplug_format_factory.h\"

MPLUG_FORMAT(${PLUGIN_CLASS})
")
```

Benefits:
- No manual entry point files to maintain
- Plugin class name passed once to CMake function
- Consistent pattern across all formats

### Plugin Deployment

Unified deployment system in `cmake/MPlugDeploy.cmake`:
- `MPLUG_DEPLOY_PLUGINS` option enables deployment
- `MPLUG_DEPLOY_METHOD` chooses SYMLINK (dev) or COPY (release)
- Platform-specific paths handled automatically

### VST3 SDK Integration

Required SDK sources (defined in `MPlugVST3.cmake`):
```cmake
set(VST3_SDK_ALL_SOURCES
  # Base
  base/source/baseiids.cpp
  base/source/fobject.cpp
  base/source/fstring.cpp
  base/source/updatehandler.cpp
  base/thread/source/flock.cpp
  # Plug interfaces
  pluginterfaces/base/funknown.cpp
  pluginterfaces/base/ustring.cpp
  pluginterfaces/base/coreiids.cpp
  # Common
  public.sdk/source/common/commoniids.cpp
  public.sdk/source/common/pluginview.cpp
  # VST
  public.sdk/source/vst/vstbus.cpp
  public.sdk/source/vst/vstcomponent.cpp
  public.sdk/source/vst/vstcomponentbase.cpp
  public.sdk/source/vst/vstinitiids.cpp
  public.sdk/source/vst/vstparameters.cpp
  public.sdk/source/vst/vstsinglecomponenteffect.cpp
  # Factory + platform entry
  public.sdk/source/main/pluginfactory.cpp
  public.sdk/source/main/macmain.cpp  # or dllmain.cpp/linuxmain.cpp
)
```

## Validation

### VST3 Validator

Build from SDK (requires Xcode generator for macOS):
```bash
cmake -G Xcode -B build/vst3sdk modules/vst3sdk
cmake --build build/vst3sdk --config Release --target validator
```

Run:
```bash
./build/vst3sdk/bin/Release/validator path/to/plugin.vst3
```

Key tests:
- Bus arrangement negotiation (mono, stereo, surround)
- Parameter persistence
- State save/restore
- Process accuracy

### CLAP Validator

```bash
clap-validator validate path/to/plugin.clap
```

### AudioUnit Validator (auval)

```bash
auval -v aufx subtype mfgr  # Effect
auval -v aumu subtype mfgr  # Instrument
auval -v aumi subtype mfgr  # MIDI processor
```

Note: Plugins must be deployed to `~/Library/Audio/Plug-Ins/Components/` for auval to find them.

## Key Learnings

1. **VST3 SDK Quirks**:
   - `vstsinglecomponenteffect.cpp` internally includes `vsteditcontroller.cpp`
   - Always use `RELEASE=1` to avoid debug assertions in SDK
   - `DEF_CLASS2` macro is sensitive to argument count

2. **Buffer Safety**:
   - Always pre-allocate for maximum channel configuration
   - Use scratch buffers (silence/discard) for missing channels
   - Plugin code should never access channels beyond what's provided

3. **Flexible vs Fixed I/O**:
   - Most utility plugins (gain, EQ) should be flexible
   - Asymmetric plugins (mono-to-stereo) must be fixed
   - Sidechain inputs should be optional

4. **AudioUnit Registration**:
   - macOS caches AudioUnit info - kill `AudioComponentRegistrar` to refresh
   - Subtypes are 4-character codes (case-sensitive)

5. **Git History Cleanup**:
   - Use `git filter-repo` (not `filter-branch`) for removing files from history
   - Remember to update CMakeLists.txt after removing tracked files
