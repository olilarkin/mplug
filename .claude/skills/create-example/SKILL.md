---
name: Create Example Plugin
description: >-
  This skill should be used when the user asks to "create a new example",
  "add an example plugin", "scaffold a plugin example", "new effect example",
  "new synth example", "add a new plugin to examples/", or wants to create
  a new MPLUG example plugin from scratch.
---

# Create Example Plugin

Scaffold a complete MPLUG example plugin with all required files, CMake integration, and concept compliance.

## Overview

Every MPLUG example plugin lives in `examples/<name>/` and consists of:
- `src/<plugin_file>.h` - Plugin class header (static metadata + declarations)
- `src/<plugin_file>.cpp` - Implementation (lifecycle, processing, parameters)
- `CMakeLists.txt` - Build configuration for all plugin formats
- Entry in `examples/CMakeLists.txt` via `add_subdirectory()`

## Step 1: Gather Requirements

Before creating any files, determine:

1. **Plugin name** - e.g. "MPlug Chorus" (display name), `MPlugChorus` (class name)
2. **Plugin type** - Effect (has audio input) or Instrument (no audio input, processes MIDI)
3. **Description** - One-line description for CLAP/VST3 metadata
4. **Parameters** - List of parameters with name, range, default, unit
5. **Bus configuration** - Input/output channel counts (most effects: stereo in/out)
6. **AU subtype** - Unique 4-character code; check existing subtypes and run `auval -a` to avoid conflicts with system plugins
7. **CLAP features** - From: `audio-effect`, `instrument`, `synthesizer`, `analyzer`, `utility`, `stereo`, `mono`, `surround`, `distortion`, `compressor`, `delay`, `reverb`, `chorus`, `flanger`, `phaser`, `equalizer`, `filter`

## Step 2: Create Plugin Header

Create `examples/<name>/src/mplug_<name>.h`.

The header defines the plugin class satisfying the `mplug::Plugin` concept. Required static constexpr methods:

| Method | Returns | Purpose |
|--------|---------|---------|
| `name()` | `std::string_view` | Display name |
| `inputBusCount()` | `std::size_t` | Number of input buses (0 for instruments) |
| `outputBusCount()` | `std::size_t` | Number of output buses |
| `inputBusInfo(index)` | `mplug::BusInfo` | Input bus name + channel count |
| `outputBusInfo(index)` | `mplug::BusInfo` | Output bus name + channel count |
| `parameterCount()` | `std::size_t` | Total parameter count |
| `parameterInfo(index)` | `mplug::ParameterInfo` | Parameter metadata (designated initializers) |

Required non-static methods:
- `void prepare(double sampleRate, int maxBlockSize)`
- `void reset()`
- `void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept`
- `double getParameterValue(std::size_t index) const`
- `void setParameterValue(std::size_t index, double value)`

For instruments, add:
- `static constexpr bool processesMidi() { return true; }`
- `void process(mplug::AudioInputsView, mplug::AudioOutputsView, mplug::MidiEventsView) noexcept`

End the header with a `static_assert` to verify concept satisfaction:
```cpp
static_assert(mplug::Plugin<ClassName>, "ClassName must satisfy the Plugin concept");
```

For the full API reference including `ParameterInfo` fields, `ParameterUnit` values, `ParameterFlags`, and `BusInfo` options, consult `references/api-reference.md`.

### Code Style Reminders

- 2-space indent, Allman braces, 200-char line limit
- `mPrefix` for members, `pPointer`, `sStatic`
- Use `std::atomic<double>` for parameters (thread-safe host/audio thread access)
- Use designated initializers for `ParameterInfo`: `.name = "X", .defaultValue = 0.5`
- Parameters with discrete values: use `ParameterFlags::Stepped` + `valueStrings`

## Step 3: Create Plugin Implementation

Create `examples/<name>/src/mplug_<name>.cpp`.

Implement `prepare()`, `reset()`, `process()`, `getParameterValue()`, `setParameterValue()`.

Processing guidelines:
- Load atomic parameters with `std::memory_order_relaxed`
- Use `inputs.getNumChannels()`, `inputs.getNumFrames()`, `inputs.getChannel(ch)`, `channel.getSample(0, frame)`
- Process all channels, handle channel count mismatches with `std::min`
- Keep `process()` real-time safe: no allocation, no locks, no I/O

## Step 4: Create CMakeLists.txt

Create `examples/<name>/CMakeLists.txt` following this structure:

```cmake
# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  mplug_add_plugin(<TargetName>
    PLUGIN_CLASS <ClassName>
    PLUGIN_HEADER src/<header>.h
    PLUGIN_ID "com.mplug.<id>"
    AU_SUBTYPE "<4chr>"
    # AU_TYPE "aumu"  # Only for instruments (default is "aufx" for effects)
    CLAP_DESCRIPTION "<description>"
    CLAP_FEATURES "<feature1>" "<feature2>"
    # VST3_CATEGORY "Instrument|Synth"  # Only for instruments
    APP_NAME "<Display Name>"
    SOURCES
      src/<header>.h
      src/<impl>.cpp
  )
endif()
```

For instruments, add `AU_TYPE "aumu"` and `VST3_CATEGORY "Instrument|Synth"`.

## Step 5: Register in Parent CMakeLists.txt

Add `add_subdirectory(<name>)` to `examples/CMakeLists.txt` in the appropriate section:
- Regular examples: add alphabetically in the main list
- Faust examples: inside the `if(MPLUG_ENABLE_FAUST)` block

## Step 6: Build and Verify

```bash
cmake --preset debug && cmake --build --preset debug --target <TargetName>
```

If the plugin satisfies the `mplug::Plugin` concept, it will compile. If not, the `static_assert` gives a clear error.

## Additional Resources

### Reference Files

- **`references/api-reference.md`** - Complete MPLUG API types: ParameterInfo, ParameterUnit, ParameterFlags, BusInfo, BusType, BusFlags, MidiEvent, EditorSize, WindowType, and the Plugin/Voice concepts
