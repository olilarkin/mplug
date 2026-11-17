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
  { T::inputBusCount() } -> std::convertible_to<std::size_t>;
  { T::outputBusCount() } -> std::convertible_to<std::size_t>;
  { T::inputBusInfo(std::size_t{}) } -> std::convertible_to<BusInfo>;
  { T::outputBusInfo(std::size_t{}) } -> std::convertible_to<BusInfo>;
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

## Bus Configuration

### BusInfo Structure

Each bus is described by a `BusInfo` struct:

```cpp
struct BusInfo
{
  std::string_view name;
  int channelCount = 0;
  BusType type = BusType::Main;
  BusFlags flags = BusFlags::None;
};
```

### Bus Types

```cpp
enum class BusType
{
  Main,      // Primary audio bus
  Aux,       // Auxiliary bus (e.g., additional outputs)
  SideChain  // Sidechain input for dynamics processing
};
```

### Bus Flags

```cpp
enum class BusFlags : uint32_t
{
  None = 0,
  Optional = 1 << 0,           // Bus may be disconnected
  FlexibleChannels = 1 << 1,   // Supports any channel count (n×n)
};
```

## Plugin Types

### Effect Plugin (aufx)

Standard audio effect with matched input/output:

```cpp
class MyEffect
{
public:
  static constexpr std::string_view name() { return "My Effect"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  // ...
};
```

### Instrument Plugin (aumu)

Instruments have no audio input and declare MIDI support:

```cpp
class MySynth
{
public:
  static constexpr std::string_view name() { return "My Synth"; }
  static constexpr bool processesMidi() { return true; }  // Required for instruments
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  // ...
};
```

### MIDI Effect Plugin (aumf)

MIDI effects process MIDI without audio I/O:

```cpp
class MyMidiEffect
{
public:
  static constexpr std::string_view name() { return "My MIDI Effect"; }
  static constexpr bool processesMidi() { return true; }
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 0; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {}; }
  // ...
};
```

## Advanced Bus Configurations

### Sidechain Input

For dynamics processors that need a sidechain:

```cpp
static constexpr std::size_t inputBusCount() { return 2; }

static constexpr mplug::BusInfo inputBusInfo(std::size_t index)
{
  if (index == 0) return {"Input", 2, mplug::BusType::Main};
  if (index == 1) return {"Sidechain", 2, mplug::BusType::SideChain};
  return {};
}
```

### Multi-Output (Aux Buses)

For plugins with multiple output destinations (e.g., drum machines):

```cpp
static constexpr std::size_t outputBusCount() { return 5; }

static constexpr mplug::BusInfo outputBusInfo(std::size_t index)
{
  constexpr std::array<mplug::BusInfo, 5> buses = {{
    {"Main", 2, mplug::BusType::Main},
    {"Kick", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
    {"Snare", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
    {"HiHat", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
    {"Toms", 2, mplug::BusType::Aux, mplug::BusFlags::Optional}
  }};
  return buses[index];
}
```

### Mono-to-Stereo

For plugins that expand mono to stereo:

```cpp
static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 1}; }
static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
```

### Surround (5.1)

For surround processing:

```cpp
static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 6}; }
static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 6}; }
```

### Flexible Channel Count (n×n)

For plugins that work with any channel count:

```cpp
static constexpr mplug::BusInfo inputBusInfo(std::size_t)
{
  return {"Input", 2, mplug::BusType::Main, mplug::BusFlags::FlexibleChannels};
}

static constexpr mplug::BusInfo outputBusInfo(std::size_t)
{
  return {"Output", 2, mplug::BusType::Main, mplug::BusFlags::FlexibleChannels};
}
```

When `FlexibleChannels` is set, the AU adapter reports `{-1, -2}` to the host, indicating the plugin supports any n×n configuration (1-1, 2-2, 4-4, 5.1, 7.1, etc.).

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
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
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

## AU Types

| Type | Description | Input | Output | MIDI |
|------|-------------|-------|--------|------|
| `aufx` | Audio effect | Yes | Yes | No |
| `aumu` | Music instrument | No | Yes | Yes |
| `aumf` | MIDI effect | No | No | Yes |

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
- `kAudioUnitProperty_MakeConnection`
- Property listener add/remove
- Render notify add/remove

### MIDI Properties
- `kMusicDeviceMIDIEventSelect` (only for plugins with `processesMidi() = true`)

Incoming messages are queued lock-free and delivered to the plugin's `process(inputs, outputs, midiEvents)` overload on the next render, each with its sample offset in the block. Messages `MidiEvent` cannot represent (program change, SysEx) are dropped.

## Channel Configuration Reporting

The adapter reports channel capabilities via `kAudioUnitProperty_SupportedNumChannels`:

| Configuration | Reported |
|---------------|----------|
| Fixed stereo (2→2) | `{2, 2}` |
| Mono to stereo (1→2) | `{1, 2}` |
| Surround (6→6) | `{6, 6}` |
| Optional buses | Multiple configs (required-only + all buses) |
| Flexible n×n | `{-1, -2}` (wildcard) |

## Audio Buffer Types

mplug provides type aliases for cleaner code:

```cpp
namespace mplug
{
  using AudioInputsView = choc::buffer::ChannelArrayView<const float>;
  using AudioOutputsView = choc::buffer::ChannelArrayView<float>;
}
```

The `process()` method signature becomes:

```cpp
void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
{
  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      outputChannel.getSample(0, frame) = inputChannel.getSample(0, frame) * gain;
    }
  }
}
```

## Thread Safety

- Parameters use `std::atomic<double>` for thread-safe access
- Property listeners are protected by a mutex
- Render notify callbacks are protected by a mutex
- The `process()` method must be `noexcept` for real-time safety

## Example Plugins

The following example plugins demonstrate various configurations:

| Plugin | Type | Configuration | Features |
|--------|------|---------------|----------|
| `MPlugGain` | aufx | 2→2 | Simple stereo effect |
| `MPlugSynth` | aumu | 0→2 | Instrument with MIDI |
| `MonoToStereo` | aufx | 1→2 | Channel expansion |
| `SidechainCompressor` | aufx | 2+2→2 | Sidechain input |
| `SurroundReverb` | aufx | 6→6 | 5.1 surround |
| `DrumMachine` | aumu | 0→2+8 | Multi-output instrument |
| `MidiArpeggiator` | aumf | 0→0 | MIDI effect |
| `MultiChannelGain` | aufx | n→n | Flexible channel count |

## Deployment

Set `MPLUG_DEPLOY_PLUGINS=ON` to automatically copy the built plugin to:
```
~/Library/Audio/Plug-Ins/Components/
```

## Validation

Run `auval` to validate the AudioUnit:

```bash
# Effect
auval -v aufx gain MPlg

# Instrument
auval -v aumu synt MPlg

# MIDI Effect
auval -v aumf marp MPlg
```

All validation tests should pass for a properly implemented plugin:

```
AU VALIDATION SUCCEEDED.
```

## Troubleshooting

### Plugin not found by auval

After installing a new plugin, the AU cache may need refreshing:

```bash
killall -9 AudioComponentRegistrar
```

### Channel configuration issues

Use `auval -v` to see reported channel capabilities:

```
Reported Channel Capabilities (explicit):
      [2, 2]

Input/Output Channel Handling:
1-1   1-2   1-4   1-5   1-6   1-7   1-8   2-2   ...
                                          X
```

### MIDI warning for effects

If you see "AU implements MusicDeviceMIDIEvent but is of type 'aufx'", ensure your effect plugin does **not** declare `processesMidi()` or returns `false`.
