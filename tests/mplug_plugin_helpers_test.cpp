#include <catch2/catch_test_macros.hpp>
#include <mplug/mplug_plugin.h>

using namespace mplug;

// =============================================================================
// Mock Plugins for Testing
// =============================================================================

// A minimal effect plugin with stereo I/O
class MockStereoEffect
{
public:
  static constexpr std::string_view name() { return "Mock Stereo Effect"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 1; }
  static constexpr ParameterInfo parameterInfo(std::size_t)
  {
    return {"Gain", "G", -60.0, 12.0, 0.0};
  }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// An instrument with MIDI input, no audio input
class MockInstrument
{
public:
  static constexpr std::string_view name() { return "Mock Instrument"; }
  static constexpr bool processesMidi() { return true; }
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 2; }
  static constexpr ParameterInfo parameterInfo(std::size_t index)
  {
    if (index == 0) return {"Frequency", "Freq", 20.0, 2000.0, 440.0, ParameterFlags::Automatable, ParameterUnit::Hertz};
    return {"Amplitude", "Amp", 0.0, 100.0, 50.0, ParameterFlags::Automatable, ParameterUnit::Percent};
  }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// A MIDI effect that generates MIDI
class MockMidiEffect
{
public:
  static constexpr std::string_view name() { return "Mock MIDI Effect"; }
  static constexpr bool processesMidi() { return true; }
  static constexpr bool generatesMidi() { return true; }
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 0; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
  MidiEventsView midiOutput() const noexcept { return {}; }
};

// A multi-bus effect (main + sidechain)
class MockSidechainEffect
{
public:
  static constexpr std::string_view name() { return "Mock Sidechain Effect"; }
  static constexpr std::size_t inputBusCount() { return 2; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t index)
  {
    if (index == 0) return {"Main", 2, BusType::Main};
    return {"Sidechain", 2, BusType::SideChain, BusFlags::Optional};
  }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// A flexible channel plugin
class MockFlexibleChannelPlugin
{
public:
  static constexpr std::string_view name() { return "Mock Flexible"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t)
  {
    return {"Input", 2, BusType::Main, BusFlags::FlexibleChannels};
  }
  static constexpr BusInfo outputBusInfo(std::size_t)
  {
    return {"Output", 2, BusType::Main, BusFlags::FlexibleChannels};
  }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// A plugin with an editor
class MockPluginWithEditor
{
public:
  static constexpr std::string_view name() { return "Mock With Editor"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  static constexpr bool hasEditor() { return true; }
  static constexpr EditorSize defaultEditorSize() { return {800, 600}; }
  static constexpr bool editorResizable() { return true; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// A mono-to-stereo plugin
class MockMonoToStereo
{
public:
  static constexpr std::string_view name() { return "Mock Mono To Stereo"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 1}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// A surround plugin with multiple output buses
class MockSurroundPlugin
{
public:
  static constexpr std::string_view name() { return "Mock Surround"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 3; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 6}; }  // 5.1
  static constexpr BusInfo outputBusInfo(std::size_t index)
  {
    if (index == 0) return {"Main", 6};      // 5.1
    if (index == 1) return {"Headphones", 2};
    return {"Aux", 2, BusType::Aux, BusFlags::Optional};
  }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

// =============================================================================
// Plugin Concept Satisfaction Tests
// =============================================================================

TEST_CASE("Plugin concept satisfied by mock plugins", "[plugin][concept]")
{
  static_assert(Plugin<MockStereoEffect>, "MockStereoEffect should satisfy Plugin concept");
  static_assert(Plugin<MockInstrument>, "MockInstrument should satisfy Plugin concept");
  static_assert(Plugin<MockMidiEffect>, "MockMidiEffect should satisfy Plugin concept");
  static_assert(Plugin<MockSidechainEffect>, "MockSidechainEffect should satisfy Plugin concept");
  static_assert(Plugin<MockFlexibleChannelPlugin>, "MockFlexibleChannelPlugin should satisfy Plugin concept");
  static_assert(Plugin<MockPluginWithEditor>, "MockPluginWithEditor should satisfy Plugin concept");
  static_assert(Plugin<MockMonoToStereo>, "MockMonoToStereo should satisfy Plugin concept");
  static_assert(Plugin<MockSurroundPlugin>, "MockSurroundPlugin should satisfy Plugin concept");

  REQUIRE(true);  // Compile-time checks passed
}

// =============================================================================
// totalInputChannels Tests
// =============================================================================

TEST_CASE("totalInputChannels for stereo effect", "[plugin][channels]")
{
  constexpr auto channels = totalInputChannels<MockStereoEffect>();
  static_assert(channels == 2, "Stereo effect should have 2 input channels");
  REQUIRE(channels == 2);
}

TEST_CASE("totalInputChannels for instrument (no audio input)", "[plugin][channels]")
{
  constexpr auto channels = totalInputChannels<MockInstrument>();
  static_assert(channels == 0, "Instrument should have 0 input channels");
  REQUIRE(channels == 0);
}

TEST_CASE("totalInputChannels for sidechain effect", "[plugin][channels]")
{
  constexpr auto channels = totalInputChannels<MockSidechainEffect>();
  static_assert(channels == 4, "Sidechain effect should have 4 input channels (2 main + 2 sidechain)");
  REQUIRE(channels == 4);
}

TEST_CASE("totalInputChannels for mono-to-stereo", "[plugin][channels]")
{
  constexpr auto channels = totalInputChannels<MockMonoToStereo>();
  static_assert(channels == 1, "Mono-to-stereo should have 1 input channel");
  REQUIRE(channels == 1);
}

TEST_CASE("totalInputChannels for surround plugin", "[plugin][channels]")
{
  constexpr auto channels = totalInputChannels<MockSurroundPlugin>();
  static_assert(channels == 6, "Surround plugin should have 6 input channels (5.1)");
  REQUIRE(channels == 6);
}

// =============================================================================
// totalOutputChannels Tests
// =============================================================================

TEST_CASE("totalOutputChannels for stereo effect", "[plugin][channels]")
{
  constexpr auto channels = totalOutputChannels<MockStereoEffect>();
  static_assert(channels == 2, "Stereo effect should have 2 output channels");
  REQUIRE(channels == 2);
}

TEST_CASE("totalOutputChannels for instrument", "[plugin][channels]")
{
  constexpr auto channels = totalOutputChannels<MockInstrument>();
  static_assert(channels == 2, "Instrument should have 2 output channels");
  REQUIRE(channels == 2);
}

TEST_CASE("totalOutputChannels for MIDI effect (no audio)", "[plugin][channels]")
{
  constexpr auto channels = totalOutputChannels<MockMidiEffect>();
  static_assert(channels == 0, "MIDI effect should have 0 output channels");
  REQUIRE(channels == 0);
}

TEST_CASE("totalOutputChannels for mono-to-stereo", "[plugin][channels]")
{
  constexpr auto channels = totalOutputChannels<MockMonoToStereo>();
  static_assert(channels == 2, "Mono-to-stereo should have 2 output channels");
  REQUIRE(channels == 2);
}

TEST_CASE("totalOutputChannels for surround plugin", "[plugin][channels]")
{
  constexpr auto channels = totalOutputChannels<MockSurroundPlugin>();
  static_assert(channels == 10, "Surround plugin should have 10 output channels (6 + 2 + 2)");
  REQUIRE(channels == 10);
}

// =============================================================================
// processesMidi Tests
// =============================================================================

TEST_CASE("processesMidi returns false for effect without MIDI", "[plugin][midi]")
{
  constexpr auto midi = processesMidi<MockStereoEffect>();
  static_assert(midi == false, "Stereo effect should not process MIDI");
  REQUIRE_FALSE(midi);
}

TEST_CASE("processesMidi returns true for instrument", "[plugin][midi]")
{
  constexpr auto midi = processesMidi<MockInstrument>();
  static_assert(midi == true, "Instrument should process MIDI");
  REQUIRE(midi);
}

TEST_CASE("processesMidi returns true for MIDI effect", "[plugin][midi]")
{
  constexpr auto midi = processesMidi<MockMidiEffect>();
  static_assert(midi == true, "MIDI effect should process MIDI");
  REQUIRE(midi);
}

// =============================================================================
// generatesMidi Tests
// =============================================================================

TEST_CASE("generatesMidi returns false for effect", "[plugin][midi]")
{
  constexpr auto generates = generatesMidi<MockStereoEffect>();
  static_assert(generates == false, "Stereo effect should not generate MIDI");
  REQUIRE_FALSE(generates);
}

TEST_CASE("generatesMidi returns false for instrument", "[plugin][midi]")
{
  constexpr auto generates = generatesMidi<MockInstrument>();
  static_assert(generates == false, "Instrument should not generate MIDI");
  REQUIRE_FALSE(generates);
}

TEST_CASE("generatesMidi returns true for MIDI effect", "[plugin][midi]")
{
  constexpr auto generates = generatesMidi<MockMidiEffect>();
  static_assert(generates == true, "MIDI effect should generate MIDI");
  REQUIRE(generates);
}

// =============================================================================
// hasFlexibleChannels Tests
// =============================================================================

TEST_CASE("hasFlexibleChannels returns false for fixed channel plugin", "[plugin][channels]")
{
  constexpr auto flexible = hasFlexibleChannels<MockStereoEffect>();
  static_assert(flexible == false, "Stereo effect should not have flexible channels");
  REQUIRE_FALSE(flexible);
}

TEST_CASE("hasFlexibleChannels returns true for flexible plugin", "[plugin][channels]")
{
  constexpr auto flexible = hasFlexibleChannels<MockFlexibleChannelPlugin>();
  static_assert(flexible == true, "Flexible plugin should have flexible channels");
  REQUIRE(flexible);
}

TEST_CASE("hasFlexibleChannels checks both input and output buses", "[plugin][channels]")
{
  // MockFlexibleChannelPlugin has flexible on both input and output
  constexpr auto flexible = hasFlexibleChannels<MockFlexibleChannelPlugin>();
  REQUIRE(flexible);
}

// =============================================================================
// hasEditor Tests
// =============================================================================

TEST_CASE("hasEditor returns false for plugin without editor", "[plugin][editor]")
{
  constexpr auto editor = hasEditor<MockStereoEffect>();
  static_assert(editor == false, "Stereo effect should not have editor");
  REQUIRE_FALSE(editor);
}

TEST_CASE("hasEditor returns true for plugin with editor", "[plugin][editor]")
{
  constexpr auto editor = hasEditor<MockPluginWithEditor>();
  static_assert(editor == true, "Plugin with editor should have editor");
  REQUIRE(editor);
}

// =============================================================================
// defaultEditorSize Tests
// =============================================================================

TEST_CASE("defaultEditorSize returns zero for plugin without editor", "[plugin][editor]")
{
  constexpr auto size = defaultEditorSize<MockStereoEffect>();
  static_assert(size.width == 0, "Plugin without editor should have 0 width");
  static_assert(size.height == 0, "Plugin without editor should have 0 height");
  REQUIRE(size.width == 0);
  REQUIRE(size.height == 0);
}

TEST_CASE("defaultEditorSize returns correct size for plugin with editor", "[plugin][editor]")
{
  constexpr auto size = defaultEditorSize<MockPluginWithEditor>();
  static_assert(size.width == 800, "Plugin with editor should have 800 width");
  static_assert(size.height == 600, "Plugin with editor should have 600 height");
  REQUIRE(size.width == 800);
  REQUIRE(size.height == 600);
}

// =============================================================================
// editorResizable Tests
// =============================================================================

TEST_CASE("editorResizable returns false for plugin without editor", "[plugin][editor]")
{
  constexpr auto resizable = editorResizable<MockStereoEffect>();
  static_assert(resizable == false, "Plugin without editor should not be resizable");
  REQUIRE_FALSE(resizable);
}

TEST_CASE("editorResizable returns true for plugin with resizable editor", "[plugin][editor]")
{
  constexpr auto resizable = editorResizable<MockPluginWithEditor>();
  static_assert(resizable == true, "Plugin with resizable editor should be resizable");
  REQUIRE(resizable);
}

// =============================================================================
// MidiCapablePlugin Concept Tests
// =============================================================================

TEST_CASE("MidiCapablePlugin concept for instrument", "[plugin][concept][midi]")
{
  static_assert(MidiCapablePlugin<MockInstrument>, "MockInstrument should satisfy MidiCapablePlugin concept");
  static_assert(MidiCapablePlugin<MockMidiEffect>, "MockMidiEffect should satisfy MidiCapablePlugin concept");
  REQUIRE(true);
}

TEST_CASE("MidiCapablePlugin concept not satisfied by effect", "[plugin][concept][midi]")
{
  static_assert(!MidiCapablePlugin<MockStereoEffect>, "MockStereoEffect should not satisfy MidiCapablePlugin concept");
  REQUIRE(true);
}

// =============================================================================
// Latency Tests
// =============================================================================

class MockLatencyPlugin
{
public:
  static constexpr std::string_view name() { return "Mock Latency"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }
  static constexpr uint32_t latency() { return 256; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

static_assert(Plugin<MockLatencyPlugin>, "MockLatencyPlugin should satisfy Plugin concept");

TEST_CASE("latency returns 0 for plugin without latency method", "[plugin][latency]")
{
  constexpr auto lat = latency<MockStereoEffect>();
  static_assert(lat == 0, "Plugin without latency() should return 0");
  REQUIRE(lat == 0);
}

TEST_CASE("latency returns declared value for plugin with latency method", "[plugin][latency]")
{
  constexpr auto lat = latency<MockLatencyPlugin>();
  static_assert(lat == 256, "Plugin with latency() should return declared value");
  REQUIRE(lat == 256);
}

// =============================================================================
// Tail Length Tests
// =============================================================================

// A plugin with a fixed tail declared as a static constexpr function
class MockFixedTailPlugin : public MockLatencyPlugin
{
public:
  static constexpr std::string_view name() { return "Mock Fixed Tail"; }
  static constexpr double tailSeconds() noexcept { return 2.0; }
};

// A plugin whose tail follows its state (e.g. a reverb decay parameter)
class MockVariableTailPlugin : public MockLatencyPlugin
{
public:
  static constexpr std::string_view name() { return "Mock Variable Tail"; }
  double tailSeconds() const noexcept { return mTailSeconds; }

  double mTailSeconds = 0.5;
};

static_assert(Plugin<MockFixedTailPlugin>, "MockFixedTailPlugin should satisfy Plugin concept");
static_assert(Plugin<MockVariableTailPlugin>, "MockVariableTailPlugin should satisfy Plugin concept");

TEST_CASE("hasTail returns false for plugin without tailSeconds method", "[plugin][tail]")
{
  static_assert(!hasTail<MockStereoEffect>(), "Plugin without tailSeconds() should have no tail");
  REQUIRE_FALSE(hasTail<MockStereoEffect>());
}

TEST_CASE("hasTail returns true for static and member tailSeconds", "[plugin][tail]")
{
  static_assert(hasTail<MockFixedTailPlugin>(), "Static tailSeconds() should be detected");
  static_assert(hasTail<MockVariableTailPlugin>(), "Member tailSeconds() should be detected");
  REQUIRE(hasTail<MockFixedTailPlugin>());
  REQUIRE(hasTail<MockVariableTailPlugin>());
}

TEST_CASE("tailSeconds returns 0 for plugin without tailSeconds method", "[plugin][tail]")
{
  MockStereoEffect plugin;
  REQUIRE(tailSeconds(plugin) == 0.0);
  REQUIRE(tailSamples(plugin, 48000.0) == 0);
}

TEST_CASE("tailSeconds returns the declared fixed tail", "[plugin][tail]")
{
  constexpr MockFixedTailPlugin plugin;
  static_assert(tailSeconds(plugin) == 2.0, "Fixed tail should be usable at compile time");
  REQUIRE(tailSeconds(plugin) == 2.0);
}

TEST_CASE("tailSeconds follows plugin state", "[plugin][tail]")
{
  MockVariableTailPlugin plugin;
  REQUIRE(tailSeconds(plugin) == 0.5);

  plugin.mTailSeconds = 8.0;
  REQUIRE(tailSeconds(plugin) == 8.0);
}

TEST_CASE("tailSeconds treats negative and NaN tails as no tail", "[plugin][tail]")
{
  MockVariableTailPlugin plugin;

  plugin.mTailSeconds = -1.0;
  REQUIRE(tailSeconds(plugin) == 0.0);
  REQUIRE(tailSamples(plugin, 48000.0) == 0);

  plugin.mTailSeconds = std::numeric_limits<double>::quiet_NaN();
  REQUIRE(tailSeconds(plugin) == 0.0);
  REQUIRE(tailSamples(plugin, 48000.0) == 0);
}

TEST_CASE("tailSamples converts seconds at the given sample rate", "[plugin][tail]")
{
  MockFixedTailPlugin plugin;
  REQUIRE(tailSamples(plugin, 48000.0) == 96000);
  REQUIRE(tailSamples(plugin, 44100.0) == 88200);
}

TEST_CASE("tailSamples rounds a partial sample up", "[plugin][tail]")
{
  MockVariableTailPlugin plugin;
  plugin.mTailSeconds = 1.5 / 48000.0;
  REQUIRE(tailSamples(plugin, 48000.0) == 2);
}

TEST_CASE("tailSamples returns 0 when the sample rate is not yet known", "[plugin][tail]")
{
  MockFixedTailPlugin plugin;
  REQUIRE(tailSamples(plugin, 0.0) == 0);

  MockVariableTailPlugin infinite;
  infinite.mTailSeconds = kInfiniteTail;
  REQUIRE(tailSamples(infinite, 0.0) == 0);
}

TEST_CASE("tailSamples reports an infinite tail", "[plugin][tail]")
{
  MockVariableTailPlugin plugin;
  plugin.mTailSeconds = kInfiniteTail;

  REQUIRE(tailSeconds(plugin) == kInfiniteTail);
  REQUIRE(tailSamples(plugin, 48000.0) == kInfiniteTailSamples);
}

TEST_CASE("tailSamples saturates a tail too long to represent", "[plugin][tail]")
{
  MockVariableTailPlugin plugin;
  plugin.mTailSeconds = 1.0e9;  // ~31 years
  REQUIRE(tailSamples(plugin, 48000.0) == kInfiniteTailSamples);
}
