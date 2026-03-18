# MPLUG

Modern cross-platform audio plugin framework written in C++20. Build once, deploy to CLAP, VST3, AudioUnit v2/v3, Max/MSP externals, standalone apps, CLI tools, and WebAssembly.

## Features

- **C++20 Concepts** - Type-safe plugin API without virtual function overhead
- **Multi-Format** - Single plugin code compiles to 7 different formats
- **Real-Time Safe** - Compile-time enforcement via `noexcept` and RTSAN support
- **Cross-Platform** - macOS, iOS, visionOS, Windows, Linux, WebAssembly
- **Modern CMake** - Presets, FetchContent support, automated entry point generation
- **AI Integration** - Built-in MCP server for LLM agent control via CLI

## Supported Formats

| Format | Description |
|--------|-------------|
| **CLAP** | Modern, flexible plugin standard |
| **VST3** | Industry-standard Steinberg format |
| **AudioUnit v2** | Legacy macOS format |
| **AudioUnit v3** | Modern Apple app extension (macOS/iOS/visionOS) |
| **Max/MSP** | Signal externals via Cycling '74 `min-api` |
| **Standalone App** | Native desktop application with audio/MIDI I/O |
| **CLI** | Headless processing, REPL, and MCP server |
| **WCLAP** | WebAssembly plugins for browsers |

## Platform Support

| Platform | Audio API | Formats |
|----------|-----------|---------|
| macOS 15+ | CoreAudio | All except Windows-only formats |
| iOS 18+ | CoreAudio | AUv3, App, CLI |
| visionOS 2+ | CoreAudio | AUv3, App, CLI |
| Windows | WASAPI | CLAP, VST3, Max/MSP, App, CLI |
| Linux | ALSA | CLAP, VST3, App, CLI |
| WebAssembly | Browser | WCLAP |

## Quick Start

### Building

```bash
# Configure and build (uses Ninja + ccache)
cmake --preset debug && cmake --build --preset debug

# Run tests
ctest --preset debug

# Release build
cmake --preset release && cmake --build --preset release
```

### Sanitizer Builds

```bash
cmake --preset asan && cmake --build --preset asan    # Address Sanitizer
cmake --preset tsan && cmake --build --preset tsan    # Thread Sanitizer
cmake --preset rtsan && cmake --build --preset rtsan  # Real-Time Sanitizer
```

### AUv3 Builds (requires Xcode)

```bash
cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON
xcodebuild -project build-xcode/mplug.xcodeproj -scheme MPlugGainAUv3App -destination 'generic/platform=macOS' build
```

### Max/MSP Builds

`min-api` is fetched only when `MPLUG_BUILD_MAX=ON`.

```bash
cmake -S . -B build/max -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMPLUG_BUILD_MAX=ON
cmake --build build/max --target MPlugGainMax
```

This emits both the external and a generated help patcher in `build/max/out/max`, e.g. `mplug.gain~.mxo` and `mplug.gain~.maxhelp`.

If you already have a local `min-api` checkout:

```bash
cmake -S . -B build/max -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DMPLUG_BUILD_MAX=ON \
  -DMPLUG_MIN_API_DIR=/path/to/min-api
```

## Writing a Plugin

MPLUG uses C++20 concepts instead of inheritance. Define a plain class that satisfies the `mplug::Plugin` concept:

```cpp
#include <mplug/mplug.h>

class MyGain
{
public:
  // Static metadata
  static constexpr std::string_view name() { return "My Gain"; }
  static constexpr std::string_view vendor() { return "My Company"; }
  static constexpr std::string_view id() { return "com.mycompany.mygain"; }
  static constexpr std::string_view version() { return "1.0.0"; }
  static constexpr mplug::PluginType type() { return mplug::PluginType::Effect; }

  // Bus configuration
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

  // Parameters
  static constexpr std::size_t parameterCount() { return 1; }
  static constexpr mplug::ParameterInfo parameterInfo(std::size_t)
  {
    return {"Gain", "Gain", -60.0, 12.0, 0.0, mplug::ParameterUnit::Decibels};
  }

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize) { /* ... */ }
  void reset() { /* ... */ }

  // Real-time processing (must be noexcept)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    double gain = mplug::dbToLinear(getParameterValue(0));
    auto in = inputs[0];
    auto out = outputs[0];
    for (int ch = 0; ch < out.getNumChannels(); ++ch)
      for (int i = 0; i < out.getNumFrames(); ++i)
        out.getSample(ch, i) = in.getSample(ch, i) * gain;
  }

  // Parameter access
  double getParameterValue(std::size_t index) const { return mParameters[index].load(); }
  void setParameterValue(std::size_t index, double value) { mParameters[index].store(value); }

private:
  std::array<std::atomic<double>, 1> mParameters{0.0};
};

// Verify plugin satisfies the concept
static_assert(mplug::Plugin<MyGain>);
```

### CMake Integration

```cmake
include(MPlugPlugin)

mplug_add_plugin(MyGain
  PLUGIN_CLASS MyGain
  SOURCES my_gain.cpp
  FORMATS CLAP VST3 AU APP
)
```

## Architecture

```
include/mplug/           # Public API (5 headers)
  mplug.h                # Main include
  mplug_types.h          # Core types (BusInfo, ParameterInfo, etc.)
  mplug_plugin.h         # Plugin concept definition
  mplug_dsp.h            # DSP utilities (dB, panning, oscillators)
  mplug_parameter_format.h  # Parameter display formatting

src/formats/             # Format adapters (header-only)
  clap/                  # CLAP adapter
  vst3/                  # VST3 adapter
  audiounit/             # AudioUnit v2 adapter
  auv3/                  # AudioUnit v3 adapter
  app/                   # Standalone application
  cli/                   # Command-line interface
  wclap/                 # WebAssembly adapter

examples/                # Example plugins
  gain/                  # Basic stereo effect
  synth/                 # MIDI synthesizer
  drums/                 # Multi-output drum machine
  sidechain/             # Sidechain compressor
  multichannel_gain/     # Flexible channel count
  midi_arp/              # MIDI processor
```

## Examples

| Example | Type | Description |
|---------|------|-------------|
| `gain` | Effect | Basic stereo gain with editor |
| `synth` | Instrument | Sine wave synthesizer |
| `drums` | Instrument | Multi-output drum machine (5 buses) |
| `sidechain` | Effect | Compressor with sidechain input |
| `multichannel_gain` | Effect | Flexible n-channel processing |
| `mono_stereo` | Effect | Mono-to-stereo conversion |
| `midi_arp` | MIDI Effect | MIDI arpeggiator |
| `surround` | Effect | Multichannel/surround demo |

## DSP Utilities

`mplug_dsp.h` provides common audio processing functions:

```cpp
// Level conversion
double linear = mplug::dbToLinear(-6.0);  // 0.5
double db = mplug::linearToDb(0.5);       // -6.02

// Panning (constant power)
auto [left, right] = mplug::constantPowerPan(0.75);  // pan right

// MIDI utilities
double freq = mplug::midiNoteToFrequency(69);  // 440 Hz
double amp = mplug::velocityToAmplitude(100);  // 0.79

// Interpolation
double v = mplug::lerp(0.0, 1.0, 0.5);  // 0.5
```

## Documentation

Detailed documentation is available in the `docs/` directory:

- [Getting Started](docs/getting-started.md) - Tutorial and concepts
- [Architecture](docs/architecture.md) - Technical deep-dive
- [AudioUnit v2](docs/audiounit-v2.md) - AU v2 specifics
- [AudioUnit v3](docs/audiounit-v3.md) - AU v3 app extension
- [Standalone App](docs/standalone-app.md) - Desktop application framework
- [CLI](docs/cli.md) - Command-line and MCP server
- [Max/MSP](docs/max-msp.md) - Max external target and `midievent` support
- [WCLAP](docs/wclap.md) - WebAssembly plugins
- [Windows Build](docs/windows-build.md) - Windows-specific notes

## Dependencies

Git submodules in `modules/`:

- **clap**, **clap-helpers** - CLAP SDK
- **vst3sdk** - Steinberg VST3 SDK
- **audiounitsdk** - Apple AudioUnit SDK
- **libremidi** - MIDI handling
- **choc** - Audio buffer utilities
- **catch2** - Testing framework
- **benchmark** - Google Benchmark

## Requirements

- CMake 3.21+
- C++20 compiler (Clang 16+, GCC 13+, MSVC 2022+)
- Ninja (recommended)
- Xcode (for AUv3 builds)

## License

See LICENSE file for details.
