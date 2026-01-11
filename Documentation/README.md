# MPLUG Documentation {#mainpage}

A modern audio plugin framework inspired by iPlug2, targeting C++20 and modern CMake. Supports multiple plugin formats with a unified API.

## Getting Started

### Quick Example

```cpp
#include <mplug/mplug.h>

class MyGain
{
public:
  static constexpr std::string_view name() { return "My Gain"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 1; }
  static constexpr mplug::ParameterInfo parameterInfo(std::size_t)
  {
    return {"Gain", "Gain", 0.0, 1.0, 0.5};
  }

  void prepare(double sampleRate, int maxBlockSize) { /* ... */ }
  void reset() { /* ... */ }

  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    for (int ch = 0; ch < outputs.getNumChannels(); ++ch)
      for (int i = 0; i < outputs.getNumFrames(); ++i)
        outputs.getSample(ch, i) = inputs.getSample(ch, i) * mGain;
  }

  double getParameterValue(std::size_t) const { return mGain; }
  void setParameterValue(std::size_t, double value) { mGain = value; }

private:
  double mGain = 0.5;
};
```

## Supported Formats

| Format | Platform | Description |
|--------|----------|-------------|
| CLAP | All | Modern plugin format with excellent host support |
| VST3 | All | Industry standard plugin format |
| AudioUnit v2 | macOS | Legacy macOS plugin format |
| AudioUnit v3 | macOS, iOS, visionOS | Modern Apple plugin format (app extension) |
| WCLAP | Web | WebAssembly CLAP for browser-based DAWs |
| Standalone | All | Standalone application wrapper |
| CLI | All | Command-line interface for testing |

## Topic Documentation

- [Architecture Overview](md_docs_2architecture.html)
- [Getting Started Guide](md_docs_2getting-started.html)
- [AudioUnit v2 Development](md_docs_2audiounit-v2.html)
- [AudioUnit v3 Development](md_docs_2audiounit-v3.html)
- [Standalone Application](md_docs_2standalone-app.html)
- [Command-Line Interface](md_docs_2cli.html)
- [WCLAP (WebAssembly)](md_docs_2wclap.html)
- [Windows Build Guide](md_docs_2windows-build.html)

## Core Concepts

### The Plugin Concept

MPLUG uses C++20 concepts to define the plugin interface. Any class satisfying the `mplug::Plugin` concept can be wrapped for any supported format:

```cpp
template<typename T>
concept Plugin = requires(T& plugin, const T& constPlugin)
{
  // Static metadata (constexpr)
  { T::name() } -> std::convertible_to<std::string_view>;
  { T::inputBusCount() } -> std::convertible_to<std::size_t>;
  { T::outputBusCount() } -> std::convertible_to<std::size_t>;
  { T::parameterCount() } -> std::convertible_to<std::size_t>;

  // Lifecycle
  { plugin.prepare(double{}, int{}) } -> std::same_as<void>;
  { plugin.reset() } -> std::same_as<void>;

  // Processing (noexcept for RT safety)
  requires noexcept(plugin.process(...));

  // Parameter access
  { constPlugin.getParameterValue(std::size_t{}) } -> std::convertible_to<double>;
  { plugin.setParameterValue(std::size_t{}, double{}) } -> std::same_as<void>;
};
```

### Parameter System

Parameters are defined with metadata for display and automation:

```cpp
struct ParameterInfo
{
  std::string_view name;       // Full parameter name
  std::string_view shortName;  // Abbreviated name for compact displays
  double minValue;             // Minimum value
  double maxValue;             // Maximum value
  double defaultValue;         // Default value
  ParameterFlags flags;        // Automatable, Stepped, Hidden, etc.
  ParameterUnit unit;          // Decibels, Percent, Hertz, etc.

  // For enumerated parameters
  const std::string_view* valueStrings = nullptr;  // Array of display strings
  std::size_t valueStringCount = 0;                // Number of value strings
};
```

### Enumerated Parameters

For parameters with discrete choices (like algorithm selection), use value strings:

```cpp
// Define value strings as a constexpr array
constexpr std::string_view kAlgorithmNames[] = {"Hard Clip", "Soft Clip", "Tube"};

static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
{
  return {
    .name = "Algorithm",
    .shortName = "Algo",
    .minValue = 0.0,
    .maxValue = 2.0,
    .defaultValue = 0.0,
    .flags = mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped,
    .unit = mplug::ParameterUnit::Generic,
    .valueStrings = kAlgorithmNames,
    .valueStringCount = 3
  };
}
```

The standalone app UI will automatically render these as dropdown menus instead of sliders.

### Audio Bus Configuration

Plugins declare their audio I/O configuration at compile time:

```cpp
struct BusInfo
{
  std::string_view name;  // Bus display name
  int channelCount;       // Number of channels (0 for flexible)
  BusType type;           // Main, Aux, or SideChain
  BusFlags flags;         // Optional, FlexibleChannels
};
```

## Building

```bash
# Configure and build (uses Ninja + ccache)
cmake --preset debug && cmake --build --preset debug
cmake --preset release && cmake --build --preset release

# Run tests
ctest --preset debug

# AUv3 builds (requires Xcode generator)
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON
```

## Target Platforms

| Platform | Minimum Version | Notes |
|----------|-----------------|-------|
| macOS | 15+ | Primary development platform |
| iOS | 18+ | Shares implementation with macOS (AUv3) |
| visionOS | 2+ | Shares implementation with macOS/iOS (AUv3) |
| Windows | 10+ | MSVC toolchain |
| Linux | - | ALSA audio backend |
| WebAssembly | - | Via Emscripten for WCLAP |

## License

TBC
