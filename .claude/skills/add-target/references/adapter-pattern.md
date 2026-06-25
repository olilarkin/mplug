# Adapter Pattern

MPLUG uses header-only template adapters to bridge between the plugin API and each target's native API. This pattern gives zero-overhead abstraction -- everything is resolved at compile time.

## Directory Structure

Each format lives in `src/formats/xxx/`:

```
src/formats/xxx/
  mplug_xxx_adapter.h      # Template adapter class (required)
  mplug_xxx_main.h         # Entry point macro (required)
  mplug_xxx_factory.h      # Factory/registration (optional, for formats needing factories)
  mplug_xxx_support.h      # Utility functions (optional, for testable logic)
  mplug_xxx_gui.h          # GUI/editor support (optional)
```

## Entry Point Macro (`mplug_xxx_main.h`)

The entry point macro is what the auto-generated source file calls. It expands to all the boilerplate needed for the target format.

### Simple Example: CLI

From `src/formats/cli/mplug_cli_main.h`:

```cpp
#pragma once
#include "mplug_cli_adapter.h"

// The macro generates a main() function
#define MPLUG_CLI(PluginClass) \
  // ... expands to main() that parses args and runs CliAdapter<PluginClass>
```

### Plugin Format Example: CLAP

From `src/formats/clap/mplug_clap_factory.h`:

```cpp
#pragma once
#include "mplug_clap_adapter.h"

// Generates clap_entry export with factory methods
#define MPLUG_CLAP(PluginClass) \
  // ... expands to clap_plugin_factory, clap_entry struct
```

### Max/MSP Example

From `src/formats/max/mplug_max_adapter.h`:

```cpp
// Generates a min-api class derived from MaxExternal
#define MPLUG_MAX_EXTERNAL_NAMED(ClassName, PluginClass, ObjectName) \
  class ClassName : public ::mplug::max::MaxExternal<ClassName, PluginClass> \
  { \
  public: \
    using MaxExternal::MaxExternal; \
    MIN_DESCRIPTION { return "MPLUG plugin: " ObjectName; }; \
    MIN_TAGS { "audio" }; \
    MIN_AUTHOR { "MPlug" }; \
    MIN_RELATED { "" }; \
  }; \
  MIN_EXTERNAL(ClassName);
```

### Auto-Generated Entry Point Source

The CMake module generates a source file at configure time. Here's what gets generated:

```cpp
// Auto-generated Xxx entry point for MPlugGain
#include "src/mplug_gain.h"          // The user's plugin header
#include "mplug_xxx_main.h"          // The format's entry point macro

MPLUG_XXX(MPlugGain)                 // Expands to all entry point boilerplate
```

This source file is compiled into the target. The `#include` path for the plugin header is relative to `CMAKE_CURRENT_SOURCE_DIR` (the example directory).

## Template Adapter Class (`mplug_xxx_adapter.h`)

The adapter wraps a plugin instance and translates between MPLUG's API and the target's native API.

### Key Responsibilities

1. **Lifecycle mapping**: Constructor, prepare/reset, destroy
2. **Audio buffer conversion**: Target buffers <-> `mplug::AudioInputsView` / `mplug::AudioOutputsView`
3. **Parameter synchronization**: Target parameter IDs <-> MPLUG parameter indices
4. **MIDI routing**: Target MIDI events <-> `mplug::MidiEventsView` (if plugin `processesMidi()`)
5. **State persistence**: Serialize/deserialize plugin state (uses `mplug_state.h` utilities)

### Skeleton

```cpp
#pragma once

#include <mplug/mplug_plugin.h>
#include <mplug/mplug_state.h>

namespace mplug::xxx
{

template<Plugin PluginType>
class XxxAdapter
{
  using PluginSample = SampleTypeOf<PluginType>;

public:
  XxxAdapter()
  {
    // Initialize parameter cache
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
      mPlugin.setParameterValue(i, PluginType::parameterInfo(i).defaultValue);
  }

  void prepare(double sampleRate, int maxBlockSize)
  {
    mPlugin.prepare(sampleRate, maxBlockSize);

    // Pre-allocate buffer management
    mInputChannelPointers.resize(totalInputChannels<PluginType>());
    mOutputChannelPointers.resize(totalOutputChannels<PluginType>());
  }

  void process(/* target-specific buffer types */)
  {
    // 1. Convert target buffers to mplug views
    // 2. Call mPlugin.process(inputs, outputs) or mPlugin.process(inputs, outputs, midiEvents)
    // 3. Convert output back if needed
  }

  // Parameter access
  double getParameter(std::size_t index) const { return mPlugin.getParameterValue(index); }
  void setParameter(std::size_t index, double value) { mPlugin.setParameterValue(index, value); }

  // State (serialization)
  std::vector<uint8_t> getState() const { return mplug::serializeState(mPlugin); }
  bool setState(std::span<const uint8_t> data) { return mplug::deserializeState(mPlugin, data); }

private:
  PluginType mPlugin;
  std::vector<PluginSample*> mInputChannelPointers;
  std::vector<PluginSample*> mOutputChannelPointers;
};

} // namespace mplug::xxx
```

### Compile-Time Feature Detection

Adapters use `if constexpr` with concepts/requires to detect optional plugin features:

```cpp
// Detect MIDI support
if constexpr (MidiCapablePlugin<PluginType>)
{
  mPlugin.process(inputs, outputs, midiEvents);
}
else
{
  mPlugin.process(inputs, outputs);
}

// Detect optional methods
if constexpr (requires { mPlugin.onActivate(); })
{
  mPlugin.onActivate();
}
```

### Buffer Conversion Pattern

Most adapters need to convert between the target's buffer format and MPLUG's `AudioInputsView`/`AudioOutputsView`:

```cpp
// Build channel pointer arrays from target's buffer layout
std::size_t channelIndex = 0;
for (std::size_t bus = 0; bus < PluginType::inputBusCount(); ++bus)
{
  auto busInfo = PluginType::inputBusInfo(bus);
  for (std::size_t ch = 0; ch < busInfo.channelCount; ++ch)
  {
    mInputChannelPointers[channelIndex++] = targetGetChannelBuffer(bus, ch);
  }
}

// Create MPLUG views
AudioInputsView inputs(mInputChannelPointers, numFrames, PluginType::inputBusCount(), ...);
AudioOutputsView outputs(mOutputChannelPointers, numFrames, PluginType::outputBusCount(), ...);
```

## Support Utilities (`mplug_xxx_support.h`)

Factor out complex, testable logic into a support header. Examples:

- `mplug_max_support.h`: Bus flattening logic (Max/MSP uses flat inlet/outlet lists, not buses)
- `mplug_max_help_patcher.h`: Auto-generates `.maxhelp` JSON from plugin metadata

These can be unit-tested independently in `tests/mplug_xxx_support_test.cpp`.
