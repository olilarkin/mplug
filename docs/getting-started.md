# Getting Started with MPlug

This tutorial will guide you through creating your first audio plugin with MPlug. We'll cover the framework architecture, C++20 features used, and the parameter system in depth.

## Table of Contents

1. [Prerequisites](#prerequisites)
2. [Building MPlug](#building-mplug)
3. [Understanding C++20 Concepts](#understanding-c20-concepts)
4. [Creating Your First Plugin](#creating-your-first-plugin)
5. [The Parameter System](#the-parameter-system)
6. [Audio Processing](#audio-processing)
7. [Building and Testing](#building-and-testing)

---

## Prerequisites

### macOS

- **Xcode Command Line Tools** or full Xcode installation
- **CMake 3.21+**: `brew install cmake`
- **Ninja** (recommended): `brew install ninja`
- **ccache** (optional, speeds up rebuilds): `brew install ccache`

### Windows

- **Visual Studio 2022** with C++ workload
- **CMake 3.21+**: Download from cmake.org or via `winget install cmake`
- **Git**: For cloning the repository

### Linux

- **GCC 11+** or **Clang 14+** with C++20 support
- **CMake 3.21+**: `sudo apt install cmake` (or your package manager)
- **Ninja**: `sudo apt install ninja-build`
- **ALSA development headers**: `sudo apt install libasound2-dev`

### Clone the Repository

```bash
git clone --recursive https://github.com/olilarkin/mplug.git
cd mplug
```

The `--recursive` flag is important as it fetches all git submodules (plugin SDKs).

---

## Building MPlug

MPlug uses CMake presets for easy building across platforms.

### macOS / Linux

```bash
# Configure and build (debug)
cmake --preset debug
cmake --build --preset debug

# Or release build
cmake --preset release
cmake --build --preset release

# Run tests
ctest --preset debug
```

### Windows

```bash
# Configure for x64
cmake --preset windows-x64

# Build debug
cmake --build --preset windows-x64

# Build release
cmake --build --preset windows-x64-release
```

### Verify the Build

After building, you'll find the example plugins in `build/debug/out/`:

- `MPlugGain.clap` - CLAP format
- `MPlugGain.vst3` - VST3 format
- `MPlugGain.component` - AudioUnit (macOS only)
- `MPlug Gain.app` - Standalone app (macOS)

---

## Understanding C++20 Concepts

MPlug heavily uses **C++20 concepts**, a powerful feature for defining type requirements. If you're new to C++20, this section will help you understand them.

### What is a Concept?

A concept is a named set of requirements that a type must satisfy. Think of it as an "interface" that's checked at compile-time, but without requiring inheritance.

### Traditional Approach (Pre-C++20)

In older frameworks, plugins typically inherit from a base class:

```cpp
// Traditional approach - inheritance
class MyPlugin : public PluginBase
{
public:
  void process(float** inputs, float** outputs, int frames) override;
  // ... must implement all virtual methods
};
```

### MPlug's Concept-Based Approach

MPlug uses a **concept** instead of inheritance:

```cpp
// MPlug approach - concept satisfaction
class MyPlugin
{
public:
  // Just implement the required functions - no inheritance needed
  static constexpr std::string_view name() { return "My Plugin"; }
  void process(AudioInputsView inputs, AudioOutputsView outputs) noexcept;
  // ... other required functions
};

// Compiler checks that MyPlugin satisfies the Plugin concept
static_assert(mplug::Plugin<MyPlugin>, "Must satisfy Plugin concept");
```

### The Plugin Concept Definition

Here's the actual `Plugin` concept from MPlug (simplified):

```cpp
template<typename T>
concept Plugin = requires(T& plugin, const T& constPlugin)
{
  // Static metadata
  { T::name() } -> std::convertible_to<std::string_view>;
  { T::parameterCount() } -> std::convertible_to<std::size_t>;
  { T::parameterInfo(std::size_t{}) } -> std::same_as<ParameterInfo>;

  // Lifecycle
  { plugin.prepare(double{}, int{}) } -> std::same_as<void>;
  { plugin.reset() } -> std::same_as<void>;

  // Processing (must be noexcept for real-time safety)
  requires noexcept(plugin.process(...));

  // Parameter access
  { constPlugin.getParameterValue(std::size_t{}) } -> std::convertible_to<double>;
  { plugin.setParameterValue(std::size_t{}, double{}) } -> std::same_as<void>;
};
```

### Reading the Concept Syntax

Let's break down the syntax:

```cpp
{ T::name() } -> std::convertible_to<std::string_view>;
```

This reads as: "The type `T` must have a static function `name()` whose return type is convertible to `std::string_view`."

```cpp
requires noexcept(plugin.process(...));
```

This reads as: "The `process()` function must be marked `noexcept`."

### Why Concepts are Better

1. **No virtual function overhead** - No vtable, direct function calls
2. **Compile-time checking** - Errors are caught before runtime
3. **Clear error messages** - The compiler tells you exactly what's missing
4. **No forced inheritance** - Your class stands alone

### The `constexpr` Keyword

You'll see `constexpr` everywhere in MPlug. This means the value is computed at **compile-time**, not runtime:

```cpp
static constexpr std::string_view name() { return "My Plugin"; }
static constexpr std::size_t parameterCount() { return 2; }
```

Benefits:
- Zero runtime cost
- Values are embedded directly in the binary
- Can be used in `static_assert` for validation

### The `if constexpr` Feature

MPlug uses `if constexpr` for compile-time branching:

```cpp
// This code is evaluated at compile-time
if constexpr (mplug::processesMidi<MyPlugin>())
{
  // Only compiled if the plugin processes MIDI
  handleMidiEvents();
}
```

The `else` branch isn't even compiled if the condition is false - it's completely removed from the binary.

---

## Creating Your First Plugin

Let's create a simple stereo gain plugin step by step.

### Step 1: Create the Plugin Header

Create `my_gain.h`:

```cpp
#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

class MyGain
{
public:
  //==========================================================================
  // STATIC METADATA (evaluated at compile-time)
  //==========================================================================

  // Plugin name shown in DAW
  static constexpr std::string_view name() { return "My Gain"; }

  // Audio bus configuration
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {"Input", 2};  // name, channel count (2 = stereo)
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {"Output", 2};
  }

  // Parameter count
  static constexpr std::size_t parameterCount() { return 1; }

  // Parameter definitions
  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    // Array of all parameters (evaluated at compile-time)
    constexpr std::array<mplug::ParameterInfo, 1> sParameters = {{
      {
        .name = "Gain",           // Full name
        .shortName = "Gain",      // Short name for small displays
        .minValue = -60.0,        // Minimum value in dB
        .maxValue = 12.0,         // Maximum value in dB
        .defaultValue = 0.0,      // Default value (unity gain)
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Decibels
      }
    }};
    return sParameters[index];
  }

  //==========================================================================
  // LIFECYCLE
  //==========================================================================

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  //==========================================================================
  // PROCESSING
  //==========================================================================

  // Must be noexcept for real-time safety!
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  //==========================================================================
  // PARAMETER ACCESS
  //==========================================================================

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  // Store parameter as atomic for thread-safe access
  std::atomic<double> mGainDb{0.0};
  double mSampleRate = 44100.0;
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<MyGain>, "MyGain must satisfy the Plugin concept");
```

### Step 2: Implement the Plugin

Create `my_gain.cpp`:

```cpp
#include "my_gain.h"

#include <cmath>

void MyGain::prepare(double sampleRate, int maxBlockSize)
{
  // Called before processing starts
  // Store sample rate for any calculations that need it
  mSampleRate = sampleRate;

  // maxBlockSize tells you the maximum number of samples per process() call
  // Use it to pre-allocate any buffers you need
  (void)maxBlockSize;  // Not needed for this simple plugin
}

void MyGain::reset()
{
  // Called when playback stops/starts
  // Reset any internal state (filters, delays, etc.)
  // This simple plugin has no state to reset
}

void MyGain::process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
{
  // Read the gain parameter (thread-safe atomic load)
  const double gainDb = mGainDb.load(std::memory_order_relaxed);

  // Convert dB to linear gain: gain = 10^(dB/20)
  const auto gain = static_cast<float>(std::pow(10.0, gainDb / 20.0));

  // Get the actual channel counts (may be less than declared maximum)
  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  // Process each channel
  for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    // Process each sample
    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      outputChannel.getSample(0, frame) = inputChannel.getSample(0, frame) * gain;
    }
  }
}

double MyGain::getParameterValue(std::size_t index) const
{
  if (index == 0)
  {
    return mGainDb.load(std::memory_order_relaxed);
  }
  return 0.0;
}

void MyGain::setParameterValue(std::size_t index, double value)
{
  if (index == 0)
  {
    mGainDb.store(value, std::memory_order_relaxed);
  }
}
```

### Step 3: Create CMakeLists.txt

Create `CMakeLists.txt` in your plugin folder:

```cmake
include(MPlugPlugin)

mplug_add_plugin(MyGain
  PLUGIN_CLASS MyGain
  PLUGIN_HEADER src/my_gain.h
  PLUGIN_ID "com.mycompany.mygain"
  AU_SUBTYPE "mgn1"
  CLAP_DESCRIPTION "A simple stereo gain plugin"
  CLAP_FEATURES "audio-effect" "utility" "stereo"
  APP_NAME "My Gain"
  SOURCES
    src/my_gain.h
    src/my_gain.cpp
)
```

This single CMake call creates all plugin formats automatically!

---

## The Parameter System

Understanding parameters is crucial for building useful plugins.

### Parameter Metadata

Each parameter is described by a `ParameterInfo` struct:

```cpp
struct ParameterInfo
{
  std::string_view name;       // "Master Volume"
  std::string_view shortName;  // "Vol" (for small displays)
  double minValue;             // Minimum value
  double maxValue;             // Maximum value
  double defaultValue;         // Initial value
  ParameterFlags flags;        // Behavior flags
  ParameterUnit unit;          // Display unit
};
```

### Parameter Units

MPlug supports these unit types for proper display formatting:

| Unit | Suffix | Use Case |
|------|--------|----------|
| `Generic` | (none) | General purpose |
| `Decibels` | dB | Volume, gain |
| `Percent` | % | Mix, blend |
| `Hertz` | Hz | Frequency |
| `Milliseconds` | ms | Short times (attack, release) |
| `Seconds` | s | Longer times (delay) |
| `Samples` | samples | Sample-accurate timing |
| `Semitones` | st | Pitch (coarse) |
| `Cents` | ct | Pitch (fine) |
| `Octaves` | oct | Pitch (large range) |
| `Pan` | (L/C/R) | Stereo panning |
| `Ratio` | :1 | Compression ratio |

### Parameter Flags

Control parameter behavior with flags:

```cpp
enum class ParameterFlags : uint32_t
{
  None = 0,
  Automatable = 1 << 0,  // Can be automated by host
  Stepped = 1 << 1,      // Discrete values (like a switch)
  Hidden = 1 << 2,       // Not shown in UI
  Bypass = 1 << 3,       // Marks the bypass parameter
  ReadOnly = 1 << 4      // Cannot be modified by user
};

// Combine flags with |
.flags = ParameterFlags::Automatable | ParameterFlags::Stepped
```

### Multiple Parameters Example

Here's how to define multiple parameters:

```cpp
static constexpr std::size_t parameterCount() { return 4; }

static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
{
  constexpr std::array<mplug::ParameterInfo, 4> sParameters = {{
    // Parameter 0: Threshold
    {
      .name = "Threshold",
      .shortName = "Thresh",
      .minValue = -60.0,
      .maxValue = 0.0,
      .defaultValue = -20.0,
      .flags = mplug::ParameterFlags::Automatable,
      .unit = mplug::ParameterUnit::Decibels
    },
    // Parameter 1: Ratio
    {
      .name = "Ratio",
      .shortName = "Ratio",
      .minValue = 1.0,
      .maxValue = 20.0,
      .defaultValue = 4.0,
      .flags = mplug::ParameterFlags::Automatable,
      .unit = mplug::ParameterUnit::Ratio
    },
    // Parameter 2: Attack
    {
      .name = "Attack",
      .shortName = "Atk",
      .minValue = 0.1,
      .maxValue = 100.0,
      .defaultValue = 10.0,
      .flags = mplug::ParameterFlags::Automatable,
      .unit = mplug::ParameterUnit::Milliseconds
    },
    // Parameter 3: Release
    {
      .name = "Release",
      .shortName = "Rel",
      .minValue = 10.0,
      .maxValue = 1000.0,
      .defaultValue = 100.0,
      .flags = mplug::ParameterFlags::Automatable,
      .unit = mplug::ParameterUnit::Milliseconds
    }
  }};
  return sParameters[index];
}
```

### Using a Switch Statement

For many parameters, a switch statement can be cleaner:

```cpp
static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
{
  using namespace mplug;

  switch (index)
  {
    case 0:
      return ParameterInfo{
        .name = "Frequency",
        .minValue = 20.0,
        .maxValue = 20000.0,
        .defaultValue = 1000.0,
        .unit = ParameterUnit::Hertz
      };
    case 1:
      return ParameterInfo{
        .name = "Resonance",
        .minValue = 0.0,
        .maxValue = 100.0,
        .defaultValue = 50.0,
        .unit = ParameterUnit::Percent
      };
    default:
      return ParameterInfo{};  // Invalid index
  }
}
```

### Thread-Safe Parameter Storage

Parameters must be accessed safely from multiple threads:
- **Audio thread**: Reads parameters in `process()` (real-time)
- **UI thread**: Writes parameters from user interaction

Use `std::atomic` for thread-safe access:

```cpp
class MyPlugin
{
private:
  // Store each parameter as atomic
  std::atomic<double> mThreshold{-20.0};
  std::atomic<double> mRatio{4.0};
  std::atomic<double> mAttack{10.0};
  std::atomic<double> mRelease{100.0};
};
```

Reading in the audio thread:

```cpp
void process(...) noexcept
{
  // Use memory_order_relaxed for best performance
  // This is safe when host coordinates parameter updates
  const double threshold = mThreshold.load(std::memory_order_relaxed);
  const double ratio = mRatio.load(std::memory_order_relaxed);
  // ... use values
}
```

Writing from UI/host:

```cpp
void setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mThreshold.store(value, std::memory_order_relaxed); break;
    case 1: mRatio.store(value, std::memory_order_relaxed); break;
    case 2: mAttack.store(value, std::memory_order_relaxed); break;
    case 3: mRelease.store(value, std::memory_order_relaxed); break;
  }
}
```

### Parameter Indices as Constants

For clearer code, define parameter indices as constants:

```cpp
class MyPlugin
{
public:
  // Parameter indices
  static constexpr std::size_t kParamThreshold = 0;
  static constexpr std::size_t kParamRatio = 1;
  static constexpr std::size_t kParamAttack = 2;
  static constexpr std::size_t kParamRelease = 3;

  static constexpr std::size_t parameterCount() { return 4; }

  // Now use them consistently
  void setParameterValue(std::size_t index, double value)
  {
    switch (index)
    {
      case kParamThreshold: mThreshold.store(value, std::memory_order_relaxed); break;
      case kParamRatio: mRatio.store(value, std::memory_order_relaxed); break;
      // ...
    }
  }
};
```

### Sample-Accurate Automation

CLAP, WCLAP, VST3, AudioUnit v2 and AudioUnit v3 hosts timestamp parameter changes with a sample offset into the block. By default a plugin gets every change in a block before its `process()` call, so automation lands on block boundaries. To have it land on the exact sample, opt in:

```cpp
static constexpr bool sampleAccurateAutomation() { return true; }
```

The format wrapper then splits each block at the parameter changes in it: it calls `setParameterValue()` for a change, then `process()` for the frames up to the next one. MIDI event offsets and the transport passed to `setTransport()` are adjusted for each part. MIDI the plugin generates is merged back with offsets from the start of the whole block. Nothing else in the plugin changes. It just sees shorter blocks while the host is automating, so per-block work such as smoothing coefficients should not assume `process()` always gets the host's block size.

Host ramps are followed in steps of `mplug::kParameterRampStepFrames` (32) frames. These are AudioUnit ramped parameter events and the linear segments between VST3 automation points. A plugin that does not opt in gets the value a ramp reaches by the end of each block. Stepped parameters jump at the end of a ramp instead of passing through the values in between.

In AAX Native, Pro Tools splits the processing buffer itself so that automation arrives within 32 samples of its breakpoint; the AAX wrapper applies each change at the start of the buffer it arrives with. VST2, Max, Python, the CLI and the standalone app have no timestamped parameter changes, so plugins are processed a block at a time there. The shared implementation is `mplug::AutomationProcessor` in `include/mplug/mplug_automation.h`.

---

## Audio Processing

### The Process Function

The heart of your plugin is the `process()` function:

```cpp
void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
```

**Key points:**
- Must be `noexcept` - no exceptions allowed in real-time code
- Called repeatedly with blocks of audio samples
- `inputs` is read-only (const)
- `outputs` is writable

### Audio Buffer Types

MPlug uses CHOC's buffer types:

```cpp
using AudioInputsView = choc::buffer::ChannelArrayView<const float>;
using AudioOutputsView = choc::buffer::ChannelArrayView<float>;
```

These are **view types** (non-owning references) providing safe access to audio data.

### Processing Pattern

```cpp
void MyPlugin::process(mplug::AudioInputsView inputs,
                       mplug::AudioOutputsView outputs) noexcept
{
  // 1. Read parameters (atomic load)
  const double param = mParam.load(std::memory_order_relaxed);

  // 2. Get buffer dimensions
  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  // 3. Process each channel
  for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    // 4. Process each sample
    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      float sample = inputChannel.getSample(0, frame);
      // ... process sample ...
      outputChannel.getSample(0, frame) = sample;
    }
  }
}
```

### MIDI Output

Plugins that generate MIDI (arpeggiators, sequencers, chord tools) declare `generatesMidi()` and expose the events from their most recent `process()` call through `midiOutput()`. The format wrapper reads it on the audio thread straight after each `process()` and forwards the events to the host:

```cpp
class MyNoteGenerator
{
public:
  MyNoteGenerator() { mOutputEvents.reserve(256); }  // Sized once: process() must not allocate

  // ... the usual Plugin concept members ...

  static constexpr bool processesMidi() { return true; }
  static constexpr bool generatesMidi() { return true; }

  void process(mplug::AudioInputsView, mplug::AudioOutputsView, mplug::MidiEventsView midiIn) noexcept
  {
    mOutputEvents.clear();  // Only this block's events

    for (const auto& event : midiIn)
    {
      if (event.type == mplug::MidiEvent::Type::NoteOn && mOutputEvents.size() < mOutputEvents.capacity())
      {
        // Echo each note an octave up, at the same sample offset
        mOutputEvents.push_back(mplug::MidiEvent::noteOn(event.note.channel, event.note.note + 12, event.note.velocity, event.sampleOffset));
      }
    }
  }

  mplug::MidiEventsView midiOutput() const noexcept { return mOutputEvents; }

private:
  std::vector<mplug::MidiEvent> mOutputEvents;
};
```

Events use the same `MidiEvent` type as MIDI input and must be in ascending `sampleOffset` order. `mplug::toMidiBytes()` in `mplug/mplug_midi.h` converts an event to raw MIDI bytes if you need them.

MIDI output is delivered by the CLAP, VST3, VST2, AudioUnit v2/v3, and WCLAP wrappers and by the standalone app (to the selected MIDI output device). AAX, Max, the CLI, and Python do not send it. For CLAP and WCLAP the plugin must also declare `processesMidi()` for its note ports to be exposed.

### Real-Time Safety Rules

In `process()`, you **must NOT**:

1. **Allocate memory**: No `new`, `malloc`, `std::vector::push_back`
2. **Lock mutexes**: No `std::mutex`, `std::lock_guard`
3. **Do I/O**: No file operations, no console output
4. **Throw exceptions**: Function must be `noexcept`
5. **Call virtual functions**: Avoid vtable lookups

**Safe operations:**
- Reading atomic values
- Math operations
- Accessing pre-allocated buffers
- Calling inline/constexpr functions

### Tail Length

Reverbs, delays, and other effects that keep sounding after their input stops should report a tail, so hosts keep processing (and extend offline renders) until the sound has rung out. Opt in by declaring `tailSeconds()`:

```cpp
class MyReverb
{
public:
  // ... the usual Plugin concept members ...

  // Can be called on the audio thread: must be noexcept and real-time safe
  double tailSeconds() const noexcept
  {
    return mDecaySeconds.load(std::memory_order_relaxed);
  }

private:
  std::atomic<double> mDecaySeconds{2.0};
};
```

For a fixed tail, a `static constexpr double tailSeconds() noexcept` works too. Return `mplug::kInfiniteTail` if the output never decays to silence (e.g. a self-oscillating effect). Plugins that don't declare `tailSeconds()` report no tail.

The tail is reported by the CLAP, VST3, VST2, AudioUnit v2/v3, and WCLAP wrappers. AAX has no tail property, so Pro Tools is not told.

### DSP Utilities

MPlug provides DSP helpers in `mplug/mplug_dsp.h`:

```cpp
#include <mplug/mplug_dsp.h>

// Decibel conversion
double linear = mplug::dsp::dbToLinear(-6.0);  // 0.501...
double dB = mplug::dsp::linearToDb(0.5);       // -6.02...

// MIDI utilities
double freq = mplug::dsp::midiNoteToFrequency(69);  // 440.0 Hz (A4)
double amp = mplug::dsp::midiVelocityToAmplitude(100);  // 0.787...

// Interpolation
double blended = mplug::dsp::lerp(0.0, 1.0, 0.5);  // 0.5

// Clamping
double clamped = mplug::dsp::clamp(1.5, 0.0, 1.0);  // 1.0
```

### Host Transport

Tempo-synced plugins (delays, LFOs, arpeggiators, sequencers) can follow the host's tempo, play state, and song position. Opt in by declaring `setTransport()`; the format wrapper calls it on the audio thread immediately before each `process()` call:

```cpp
class MyTempoDelay
{
public:
  // ... the usual Plugin concept members ...

  // Must be noexcept: it runs on the audio thread
  void setTransport(const mplug::TransportInfo& transport) noexcept
  {
    mIsPlaying = transport.isPlaying;

    // Hosts differ in what they report, so everything beyond the
    // play/record/loop flags is a std::optional
    if (transport.tempo)
    {
      mTempo = *transport.tempo;
    }
  }

private:
  bool mIsPlaying = false;
  double mTempo = 120.0;  // Used until the host reports a tempo
};
```

`TransportInfo` describes the first sample of the block:

| Field | Type | Meaning |
|-------|------|---------|
| `isPlaying`, `isRecording`, `isLooping` | `bool` | Transport state |
| `tempo` | `std::optional<double>` | Beats (quarter notes) per minute |
| `timeSignature` | `std::optional<TimeSignature>` | e.g. `{6, 8}` |
| `positionBeats` | `std::optional<double>` | Song position in quarter notes |
| `barStartBeats` | `std::optional<double>` | Start of the current bar in quarter notes |
| `positionSeconds` | `std::optional<double>` | Song position in seconds |
| `positionSamples` | `std::optional<int64_t>` | Song position in samples |
| `loopStartBeats`, `loopEndBeats` | `std::optional<double>` | Loop range in quarter notes |

An empty optional means the host did not provide that value, so keep a sensible default. `transport.samplesPerBeat(sampleRate)` converts the tempo to a quarter-note length in samples.

Transport is delivered by the CLAP, VST3, VST2, AudioUnit v2/v3, AAX, and WCLAP wrappers. The standalone app, CLI, Python, and Max wrappers and the MCP App host have no host timeline and never call `setTransport()`.

---

## Building and Testing

### Build Commands

```bash
# Debug build (fast compilation, slow execution)
cmake --preset debug && cmake --build --preset debug

# Release build (slow compilation, fast execution)
cmake --preset release && cmake --build --preset release

# Run unit tests
ctest --preset debug
```

### Sanitizer Builds

MPlug includes sanitizer presets for catching bugs:

```bash
# Address Sanitizer - catches memory errors
cmake --preset asan && cmake --build --preset asan

# Thread Sanitizer - catches data races
cmake --preset tsan && cmake --build --preset tsan

# Real-Time Sanitizer - catches real-time violations
cmake --preset rtsan && cmake --build --preset rtsan
```

The Real-Time Sanitizer is especially useful - it catches operations that are unsafe in audio callbacks (allocations, mutex locks, etc.).

### Testing Your Plugin

#### Command-Line Testing

Run your plugin headless with the CLI format:

```bash
# Process a file
./build/debug/out/bin/MyGainCli --input test.wav --output out.wav

# Set initial parameter values
./build/debug/out/bin/MyGainCli --param 0:-6.0 --input test.wav --output out.wav
```

#### Plugin Validators

Test host compatibility with official validators:

```bash
# CLAP validator
clap-validator validate build/debug/out/MyGain.clap

# VST3 validator (build from VST3 SDK)
./validator build/debug/out/MyGain.vst3

# AudioUnit validator (macOS)
auval -v aufx mgn1 Mplg
```

### Output Locations

After building, find your plugins in:

```
build/debug/out/
├── MyGain.clap           # CLAP plugin
├── MyGain.vst3/          # VST3 plugin (directory)
├── MyGain.component/     # AudioUnit (macOS)
├── My Gain.app/          # Standalone app (macOS)
└── bin/
    └── MyGainCli         # Command-line executable
```

---

## Next Steps

Now that you understand the basics:

1. **Explore the examples**: Look at `examples/synth` for instruments, `examples/sidechain` for multi-bus plugins
2. **Read the architecture docs**: See `docs/architecture.md` for deeper understanding
3. **Add a UI**: Check `docs/editor-api-design.md` for GUI integration
4. **Try WebAssembly**: See `docs/wclap.md` for building browser plugins

Happy plugin development!
