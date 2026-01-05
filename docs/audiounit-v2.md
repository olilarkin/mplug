# AudioUnit v2 Implementation

This document describes the AudioUnit v2 (AU v2) format implementation in mplug.

## Architecture Overview

The AU v2 implementation uses a **composition over inheritance** approach. Plugin authors write plain C++20 classes that satisfy a concept - no framework base classes required.

```
Plugin Class (plain C++)  →  AudioUnitAdapter<Plugin>  →  AU Factory Function
     ↑                              ↑                           ↑
  No inheritance            Composition + templates      extern "C" entry point
```

## Files

| File | Purpose |
|------|---------|
| `src/formats/audiounit/mplug_audiounit_adapter.h` | Template adapter wrapping any Plugin |
| `src/formats/audiounit/mplug_audiounit_factory.h` | Factory + `MPLUG_AUDIOUNIT` macro |
| `cmake/MPlugAudioUnit.cmake` | CMake function for building AU bundles |
| `cmake/templates/AudioUnit-Info.plist.in` | Info.plist template |

## Plugin Concept

Plugins must satisfy the `mplug::Plugin` concept defined in `include/mplug/mplug_plugin.h`:

```cpp
template<typename T>
concept Plugin = requires(T& plugin, const T& constPlugin)
{
  // Static metadata (constexpr)
  { T::name() } -> std::convertible_to<std::string_view>;
  { T::inputChannelCount() } -> std::convertible_to<int>;
  { T::outputChannelCount() } -> std::convertible_to<int>;
  { T::parameterCount() } -> std::convertible_to<std::size_t>;
  { T::parameterInfo(std::size_t{}) } -> std::same_as<ParameterInfo>;

  // Lifecycle
  { plugin.prepare(double{}, int{}) } -> std::same_as<void>;
  { plugin.reset() } -> std::same_as<void>;

  // Processing (noexcept for RT safety)
  requires noexcept(plugin.process(...));

  // Parameters
  { constPlugin.getParameterValue(std::size_t{}) } -> std::convertible_to<double>;
  { plugin.setParameterValue(std::size_t{}, double{}) } -> std::same_as<void>;
};
```

## Creating an AudioUnit

### 1. Implement the Plugin Class

```cpp
// mplug_gain.h
#include <mplug/mplug.h>
#include <choc/audio/choc_SampleBuffers.h>

class MPlugGain
{
public:
  static constexpr std::string_view name() { return "MPlug Gain"; }
  static constexpr int inputChannelCount() { return 2; }
  static constexpr int outputChannelCount() { return 2; }
  static constexpr std::size_t parameterCount() { return 1; }
  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index);

  void prepare(double sampleRate, int maxBlockSize);
  void reset();
  void process(choc::buffer::ChannelArrayView<const float> inputs,
               choc::buffer::ChannelArrayView<float> outputs) noexcept;
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  std::atomic<double> mGainDb{0.0};
};

static_assert(mplug::Plugin<MPlugGain>, "MPlugGain must satisfy the Plugin concept");
```

### 2. Register as AudioUnit

Create a `.mm` file that registers the plugin:

```cpp
// mplug_gain_au.mm
#include "mplug_gain.h"
#include "mplug_audiounit_factory.h"

MPLUG_AUDIOUNIT(MPlugGain, MPlugGainAUFactory)
```

### 3. CMake Configuration

Use the `mplug_add_audiounit()` function:

```cmake
include(MPlugAudioUnit)

mplug_add_audiounit(MPlugGain
  PLUGIN_CLASS MPlugGain
  FACTORY_NAME MPlugGainAUFactory
  IDENTIFIER "com.mplug.gain"
  MANUFACTURER "MPlg"
  SUBTYPE "gain"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/mplug_gain.h
    src/mplug_gain.cpp
    src/mplug_gain_au.mm
)
```

## CMake Function Parameters

| Parameter | Required | Description |
|-----------|----------|-------------|
| `PLUGIN_CLASS` | Yes | The C++ class name of your plugin |
| `FACTORY_NAME` | No | Factory function name (defaults to `${PLUGIN_CLASS}AUFactory`) |
| `IDENTIFIER` | Yes | Bundle identifier (e.g., `com.company.plugin`) |
| `MANUFACTURER` | No | 4-character manufacturer code (defaults to `MPlg`) |
| `SUBTYPE` | Yes | 4-character subtype code |
| `TYPE` | No | AU type: `aufx` (effect), `aumu` (instrument), `aumf` (MIDI effect) |
| `VERSION` | No | Version string (defaults to `1.0.0`) |
| `SOURCES` | Yes | Source files for the plugin |

## Supported AU Properties

The adapter implements all properties required to pass `auval` validation:

### Required Properties
- `kAudioUnitProperty_StreamFormat`
- `kAudioUnitProperty_SampleRate`
- `kAudioUnitProperty_MaximumFramesPerSlice`
- `kAudioUnitProperty_ElementCount`
- `kAudioUnitProperty_SupportedNumChannels`

### Recommended Properties
- `kAudioUnitProperty_Latency`
- `kAudioUnitProperty_TailTime`
- `kAudioUnitProperty_BypassEffect`

### Parameter Properties
- `kAudioUnitProperty_ParameterList`
- `kAudioUnitProperty_ParameterInfo`

### State Properties
- `kAudioUnitProperty_ClassInfo`
- `kAudioUnitProperty_PresentPreset`

### Callback Properties
- `kAudioUnitProperty_SetRenderCallback`
- Property listener add/remove

## Audio Buffer Format

The adapter uses CHOC's `ChannelArrayView` for audio buffers:

```cpp
void process(choc::buffer::ChannelArrayView<const float> inputs,
             choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const auto numChannels = inputs.getNumChannels();
  const auto numFrames = inputs.getNumFrames();

  for (uint32_t ch = 0; ch < numChannels; ++ch)
  {
    auto* in = inputs.getChannel(ch).data.data;
    auto* out = outputs.getChannel(ch).data.data;
    // Process...
  }
}
```

## Thread Safety

- Parameters use `std::atomic<double>` for thread-safe access
- Property listeners are protected by a mutex
- The `process()` method must be `noexcept` for real-time safety

## Deployment

Set `MPLUG_DEPLOY_PLUGINS=ON` to automatically copy the built plugin to:
```
~/Library/Audio/Plug-Ins/Components/
```

## Validation

Run `auval` to validate the AudioUnit:

```bash
auval -v aufx gain MPlg
```

All validation tests should pass for a properly implemented plugin.
