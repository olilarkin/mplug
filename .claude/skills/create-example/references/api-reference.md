# MPLUG API Reference

## ParameterInfo

Defined in `include/mplug/mplug_types.h`. Use designated initializers.

```cpp
struct ParameterInfo
{
  std::string_view name;       // Full display name
  std::string_view shortName;  // Abbreviated name (for small displays)
  double minValue;
  double maxValue;
  double defaultValue;
  ParameterFlags flags = ParameterFlags::Automatable;
  ParameterUnit unit = ParameterUnit::Generic;

  // For enumerated (stepped) parameters only:
  const std::string_view* valueStrings = nullptr;
  std::size_t valueStringCount = 0;
};
```

### Example: Continuous Parameter

```cpp
{
  .name = "Gain",
  .shortName = "Gain",
  .minValue = -60.0,
  .maxValue = 12.0,
  .defaultValue = 0.0,
  .flags = mplug::ParameterFlags::Automatable,
  .unit = mplug::ParameterUnit::Decibels
}
```

### Example: Stepped/Enum Parameter

```cpp
// Define value strings at namespace scope
constexpr std::string_view kModeNames[] = {"Clean", "Warm", "Dirty"};

// In parameterInfo():
{
  .name = "Mode",
  .shortName = "Mode",
  .minValue = 0.0,
  .maxValue = 2.0,
  .defaultValue = 0.0,
  .flags = mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped,
  .unit = mplug::ParameterUnit::Generic,
  .valueStrings = kModeNames,
  .valueStringCount = 3
}
```

## ParameterUnit

```cpp
enum class ParameterUnit
{
  Generic,       // No unit
  Decibels,      // dB
  Percent,       // %
  Hertz,         // Hz
  Milliseconds,  // ms
  Seconds,       // s
  Samples,       // samples
  Semitones,     // st
  Cents,         // cents
  Octaves,       // oct
  Pan,           // L/R pan position
  Ratio          // ratio (e.g. compressor ratio)
};
```

## ParameterFlags

```cpp
enum class ParameterFlags : uint32_t
{
  None        = 0,
  Automatable = 1 << 0,  // Can be automated by host
  Stepped     = 1 << 1,  // Discrete values (int steps)
  Hidden      = 1 << 2,  // Not shown in host UI
  Bypass      = 1 << 3,  // Plugin bypass parameter
  ReadOnly    = 1 << 4   // Display only, not editable
};
// Combine with |: ParameterFlags::Automatable | ParameterFlags::Stepped
```

## BusInfo

```cpp
struct BusInfo
{
  std::string_view name;
  int channelCount = 0;
  BusType type = BusType::Main;
  BusFlags flags = BusFlags::None;
};
```

### BusType

```cpp
enum class BusType { Main, Aux, SideChain };
```

### BusFlags

```cpp
enum class BusFlags : uint32_t
{
  None             = 0,
  Optional         = 1 << 0,  // Bus can be deactivated
  FlexibleChannels = 1 << 1   // Supports any channel count
};
```

### Common Bus Configurations

```cpp
// Stereo effect (most common)
static constexpr std::size_t inputBusCount() { return 1; }
static constexpr std::size_t outputBusCount() { return 1; }
static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

// Instrument (no input, stereo output)
static constexpr std::size_t inputBusCount() { return 0; }
static constexpr std::size_t outputBusCount() { return 1; }
static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

// Sidechain effect (main + sidechain input)
static constexpr std::size_t inputBusCount() { return 2; }
static constexpr mplug::BusInfo inputBusInfo(std::size_t index)
{
  if (index == 0) return {"Input", 2};
  return {"Sidechain", 2, mplug::BusType::SideChain};
}
```

## Plugin Concept

Defined in `include/mplug/mplug_plugin.h`. A class satisfies `mplug::Plugin` when it provides:

### Required Static Constexpr Methods

- `static constexpr std::string_view name()`
- `static constexpr std::size_t inputBusCount()`
- `static constexpr std::size_t outputBusCount()`
- `static constexpr mplug::BusInfo inputBusInfo(std::size_t)`
- `static constexpr mplug::BusInfo outputBusInfo(std::size_t)`
- `static constexpr std::size_t parameterCount()`
- `static constexpr mplug::ParameterInfo parameterInfo(std::size_t)`

### Required Instance Methods

- `void prepare(double sampleRate, int maxBlockSize)`
- `void reset()`
- `void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept`
- `double getParameterValue(std::size_t index) const`
- `void setParameterValue(std::size_t index, double value)`

### Optional Static Methods (detected via `if constexpr (requires { ... })`)

- `static constexpr bool processesMidi()` - Return `true` for instruments/MIDI effects
- `static constexpr bool generatesMidi()` - Return `true` for MIDI generators (e.g. arpeggiator)
- `static constexpr bool hasEditor()` - Return `true` if plugin has a GUI
- `static constexpr mplug::EditorSize defaultEditorSize()` - Editor dimensions
- `static constexpr bool editorResizable()` - Whether editor can be resized
- `using SampleType = double` - Process in double precision (default is `float`)

### Optional Instance Methods

- `void process(AudioInputsView, AudioOutputsView, MidiEventsView) noexcept` - MIDI-aware processing
- `void* createEditor(void* parentView, mplug::WindowType)` - Create native editor
- `void destroyEditor()` - Destroy native editor

## MidiEvent

```cpp
struct MidiEvent
{
  enum class Type : uint8_t
  {
    NoteOn, NoteOff, ControlChange, PitchBend, Aftertouch, ChannelPressure
  };

  Type type;
  int32_t sampleOffset;  // Sample offset within the audio block

  // Access via: .note.channel, .note.note, .note.velocity
  //             .control.channel, .control.controller, .control.value
  //             .pitchBend.channel, .pitchBend.value
  //             .aftertouch.channel, .aftertouch.note, .aftertouch.pressure
  //             .channelPressure.channel, .channelPressure.pressure
};

using MidiEventsView = std::span<const MidiEvent>;
```

## Synth Engine (for instruments)

Include `<mplug/mplug_synth.h>` for polyphonic synthesis support:

- `mplug::synth::VoiceBase<>` - Base class for voices
- `mplug::synth::SynthEngine<VoiceType, VoiceCount>` - Polyphonic voice manager
- `mplug::synth::ADSR` - Envelope generator
- `mplug::synth::Oscillator` - Basic waveform oscillator
- `mplug::synth::StateVariableFilter` - Multi-mode SVF filter

See `examples/synth/` for a complete polyphonic synthesizer example.

## AudioUnit Metadata

### AU_TYPE Values

- `"aufx"` - Audio effect (default, omit from CMakeLists.txt)
- `"aumu"` - Music instrument (synthesizer)
- `"aumi"` - MIDI processor
- `"aumf"` - Music effect (effect that also processes MIDI)

### AU_SUBTYPE

4-character code uniquely identifying the plugin. Must not conflict with:
- Other MPLUG examples (check `examples/*/CMakeLists.txt` for existing subtypes)
- System AudioUnits (check with `auval -a`)

## CMake mplug_add_plugin() Parameters

| Parameter | Required | Description |
|-----------|----------|-------------|
| `PLUGIN_CLASS` | Yes | C++ class name |
| `PLUGIN_HEADER` | Yes | Path to main header |
| `PLUGIN_ID` | Yes | Reverse-domain ID (e.g. `com.mplug.gain`) |
| `AU_SUBTYPE` | Yes | 4-char AudioUnit subtype |
| `AU_TYPE` | No | AudioUnit type (default: `aufx`) |
| `CLAP_DESCRIPTION` | Yes | One-line description |
| `CLAP_FEATURES` | Yes | Space-separated CLAP feature tags |
| `VST3_CATEGORY` | No | VST3 category string |
| `AAX_MANUFACTURER_ID` | No | 4-char AAX manufacturer ID |
| `AAX_PRODUCT_ID` | No | 4-char AAX product ID |
| `AAX_TYPE_ID` | No | AAX type identifier |
| `AAX_CATEGORY` | No | AAX plugin category |
| `APP_NAME` | Yes | Standalone app display name |
| `SOURCES` | Yes | Source files to compile |
| `EDITOR_SOURCES` | No | Platform-specific editor sources |
| `LINK_LIBRARIES` | No | Additional libraries to link |
