#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <mplug/mplug_automation.h>

#include <array>
#include <vector>

using namespace mplug;
using Catch::Matchers::WithinAbs;

namespace
{

// Records every process() call: its length, the parameter value during it,
// the MIDI it received and the transport it was given.
struct ProcessCall
{
  uint32_t frames = 0;
  double value = 0.0;
  double steppedValue = 0.0;  // Parameter 1
  std::vector<MidiEvent> midi;
  std::optional<int64_t> positionSamples;
};

template <bool SampleAccurate>
class RecordingPlugin
{
public:
  static constexpr std::string_view name() { return "Recording"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 1}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 1}; }
  static constexpr std::size_t parameterCount() { return 2; }
  static constexpr ParameterInfo parameterInfo(std::size_t index)
  {
    // Parameter 1 is stepped
    return {.name = "Value", .minValue = 0.0, .maxValue = 1.0, .defaultValue = 0.0, .flags = index == 1 ? ParameterFlags::Automatable | ParameterFlags::Stepped : ParameterFlags::Automatable};
  }
  static constexpr bool processesMidi() { return true; }
  static constexpr bool generatesMidi() { return true; }
  static constexpr bool sampleAccurateAutomation() { return SampleAccurate; }

  void prepare(double, int) {}
  void reset() {}

  void process(AudioInputsView, AudioOutputsView outputs) noexcept { process({}, outputs, {}); }

  void process(AudioInputsView, AudioOutputsView outputs, MidiEventsView midi) noexcept
  {
    ProcessCall call;
    call.frames = outputs.getNumFrames();
    call.value = mValues[0];
    call.steppedValue = mValues[1];
    call.midi.assign(midi.begin(), midi.end());
    call.positionSamples = mTransport.positionSamples;
    calls.push_back(call);

    // Write the parameter value into the audio so the output shows where it changed
    for (uint32_t frame = 0; frame < outputs.getNumFrames(); ++frame)
    {
      outputs.getSample(0, frame) = static_cast<float>(mValues[0]);
    }

    // Generate one note at the start of every call
    mOutput.clear();
    mOutput.push_back(MidiEvent::noteOn(0, 60, 1.0f, 0));
  }

  MidiEventsView midiOutput() const noexcept { return mOutput; }

  void setTransport(const TransportInfo& transport) noexcept { mTransport = transport; }

  double getParameterValue(std::size_t index) const { return mValues[index]; }
  void setParameterValue(std::size_t index, double value) { mValues[index] = value; }

  std::vector<ProcessCall> calls;

private:
  std::array<double, 2> mValues{};
  std::vector<MidiEvent> mOutput;
  TransportInfo mTransport;
};

using SampleAccuratePlugin = RecordingPlugin<true>;
using BlockPlugin = RecordingPlugin<false>;

static_assert(Plugin<SampleAccuratePlugin>);
static_assert(sampleAccurateAutomation<SampleAccuratePlugin>());
static_assert(!sampleAccurateAutomation<BlockPlugin>());

// Mono buffers for one block
struct Block
{
  explicit Block(uint32_t frames)
    : input(frames, 0.0f)
    , output(frames, 0.0f)
  {
  }

  AudioInputsView inputs()
  {
    mInputPointer = input.data();
    return choc::buffer::createChannelArrayView(&mInputPointer, 1, static_cast<uint32_t>(input.size()));
  }

  AudioOutputsView outputs()
  {
    mOutputPointer = output.data();
    return choc::buffer::createChannelArrayView(&mOutputPointer, 1, static_cast<uint32_t>(output.size()));
  }

  std::vector<float> input;
  std::vector<float> output;

private:
  const float* mInputPointer = nullptr;
  float* mOutputPointer = nullptr;
};

} // namespace

TEST_CASE("A plugin that does not opt in is processed once, with every change applied first", "[automation]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);
  Block block(64);

  automation.addEvent(10, 0, 0.25);
  automation.addEvent(40, 0, 0.75);
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 1);
  CHECK(plugin.calls[0].frames == 64);
  CHECK(plugin.calls[0].value == 0.75);
  CHECK(automation.pendingEvents().empty());
}

TEST_CASE("A sample-accurate plugin's block is split at each change", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  automation.addEvent(10, 0, 0.25);
  automation.addEvent(40, 0, 0.75);
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 3);
  CHECK(plugin.calls[0].frames == 10);
  CHECK(plugin.calls[0].value == 0.0);
  CHECK(plugin.calls[1].frames == 30);
  CHECK(plugin.calls[1].value == 0.25);
  CHECK(plugin.calls[2].frames == 24);
  CHECK(plugin.calls[2].value == 0.75);

  // Each part writes to its own frames of the output
  CHECK(block.output[9] == 0.0f);
  CHECK(block.output[10] == 0.25f);
  CHECK(block.output[39] == 0.25f);
  CHECK(block.output[40] == 0.75f);
  CHECK(block.output[63] == 0.75f);
}

TEST_CASE("A block without changes is processed in one call", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 1);
  CHECK(plugin.calls[0].frames == 64);
}

TEST_CASE("Changes at offset zero and at the same offset do not make empty parts", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(32);

  automation.addEvent(0, 0, 0.1);
  automation.addEvent(16, 0, 0.2);
  automation.addEvent(16, 0, 0.3);
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 2);
  CHECK(plugin.calls[0].frames == 16);
  CHECK(plugin.calls[0].value == 0.1);
  CHECK(plugin.calls[1].frames == 16);
  CHECK(plugin.calls[1].value == 0.3); // Later change at the same offset wins
}

TEST_CASE("Changes added out of order are processed in time order", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(32);

  // As a VST3 host delivers them: one parameter queue after another
  automation.addEvent(20, 0, 0.5);
  automation.addEvent(8, 1, 1.0);
  automation.addEvent(4, 0, 0.25);

  const auto pending = automation.pendingEvents();
  REQUIRE(pending.size() == 3);
  CHECK(pending[0].sampleOffset == 4);
  CHECK(pending[1].sampleOffset == 8);
  CHECK(pending[2].sampleOffset == 20);

  automation.process(block.inputs(), block.outputs());
  REQUIRE(plugin.calls.size() == 4);
  CHECK(plugin.calls[1].value == 0.25);
  CHECK(plugin.getParameterValue(1) == 1.0);
  CHECK(plugin.calls[3].value == 0.5);
}

TEST_CASE("Changes timestamped past the end of the block apply at its last frame", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(16);

  automation.addEvent(100, 0, 0.5);
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 2);
  CHECK(plugin.calls[0].frames == 15);
  CHECK(plugin.calls[1].frames == 1);
  CHECK(plugin.calls[1].value == 0.5);
}

TEST_CASE("MIDI is shared out between the parts with offsets from each part's start", "[automation][midi]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  const std::array<MidiEvent, 3> midi = {
    MidiEvent::noteOn(0, 60, 1.0f, 0),
    MidiEvent::noteOn(0, 62, 1.0f, 20),
    MidiEvent::noteOff(0, 60, 0.0f, 40),
  };

  automation.addEvent(20, 0, 0.5);
  automation.process(block.inputs(), block.outputs(), MidiEventsView{midi});

  REQUIRE(plugin.calls.size() == 2);
  REQUIRE(plugin.calls[0].midi.size() == 1);
  CHECK(plugin.calls[0].midi[0].sampleOffset == 0);
  REQUIRE(plugin.calls[1].midi.size() == 2);
  CHECK(plugin.calls[1].midi[0].note.note == 62);
  CHECK(plugin.calls[1].midi[0].sampleOffset == 0);
  CHECK(plugin.calls[1].midi[1].sampleOffset == 20);
}

TEST_CASE("MIDI output of the parts is merged with offsets from the block start", "[automation][midi]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  automation.addEvent(24, 0, 0.5);
  automation.process(block.inputs(), block.outputs());

  const auto output = automation.midiOutput();
  REQUIRE(output.size() == 2);
  CHECK(output[0].sampleOffset == 0);
  CHECK(output[1].sampleOffset == 24);

  // An unsplit block hands over the plugin's own output
  automation.process(block.inputs(), block.outputs());
  CHECK(automation.midiOutput().size() == 1);
}

TEST_CASE("Each part gets the transport at its own first sample", "[automation][transport]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  automation.setSampleRate(48000.0);
  Block block(64);

  TransportInfo transport;
  transport.isPlaying = true;
  transport.positionSamples = 1000;

  automation.setTransport(transport);
  automation.addEvent(16, 0, 0.5);
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 2);
  CHECK(plugin.calls[0].positionSamples == 1000);
  CHECK(plugin.calls[1].positionSamples == 1016);
}

TEST_CASE("advanceTransport moves positions while playing", "[automation][transport]")
{
  TransportInfo transport;
  transport.isPlaying = true;
  transport.tempo = 120.0;
  transport.timeSignature = TimeSignature{4, 4};
  transport.positionSamples = 0;
  transport.positionSeconds = 0.0;
  transport.positionBeats = 3.5;
  transport.barStartBeats = 0.0;

  // Half a beat at 120 BPM and 48 kHz is 12000 samples
  const auto advanced = advanceTransport(transport, 12000, 48000.0);
  CHECK(*advanced.positionSamples == 12000);
  CHECK_THAT(*advanced.positionSeconds, WithinAbs(0.25, 1e-12));
  CHECK_THAT(*advanced.positionBeats, WithinAbs(4.0, 1e-12));
  CHECK_THAT(*advanced.barStartBeats, WithinAbs(4.0, 1e-12));

  transport.isPlaying = false;
  const auto stopped = advanceTransport(transport, 12000, 48000.0);
  CHECK(*stopped.positionSamples == 0);
  CHECK_THAT(*stopped.positionBeats, WithinAbs(3.5, 1e-12));
}

TEST_CASE("A ramp is followed in steps and carries on into the next block", "[automation][ramp]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);

  // Ramp from 0 to 1 over 128 frames, starting at frame 0 of a 64-frame block
  Block first(64);
  automation.addEvent(0, 0, 1.0, 128);
  automation.process(first.inputs(), first.outputs());

  REQUIRE(plugin.calls.size() == 2);
  CHECK(plugin.calls[0].frames == kParameterRampStepFrames);
  CHECK_THAT(plugin.calls[0].value, WithinAbs(0.0, 1e-12));
  CHECK_THAT(plugin.calls[1].value, WithinAbs(0.25, 1e-12));
  CHECK(automation.isRamping());

  // The next block keeps ramping without new events
  Block second(64);
  automation.process(second.inputs(), second.outputs());
  REQUIRE(plugin.calls.size() == 4);
  CHECK_THAT(plugin.calls[2].value, WithinAbs(0.5, 1e-12));
  CHECK_THAT(plugin.calls[3].value, WithinAbs(0.75, 1e-12));

  // The ramp reaches its target at the start of the following block
  Block third(64);
  automation.process(third.inputs(), third.outputs());
  CHECK_THAT(plugin.calls.back().value, WithinAbs(1.0, 1e-12));
  CHECK_FALSE(automation.isRamping());
}

TEST_CASE("A change to a ramping parameter ends the ramp", "[automation][ramp]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  automation.addEvent(0, 0, 1.0, 1000);
  automation.addEvent(40, 0, 0.1);
  automation.process(block.inputs(), block.outputs());

  CHECK_FALSE(automation.isRamping());
  CHECK(plugin.calls.back().value == 0.1);
}

TEST_CASE("A plugin that does not opt in gets a ramp's value at the end of each block", "[automation][ramp]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);

  Block block(64);
  automation.addEvent(0, 0, 1.0, 128);
  automation.process(block.inputs(), block.outputs());
  automation.process(block.inputs(), block.outputs());
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 3);
  CHECK_THAT(plugin.calls[0].value, WithinAbs(0.5, 1e-12));
  CHECK_THAT(plugin.calls[1].value, WithinAbs(1.0, 1e-12));
  CHECK_THAT(plugin.calls[2].value, WithinAbs(1.0, 1e-12));
  CHECK_FALSE(automation.isRamping());
}

TEST_CASE("applyPendingEvents applies changes without processing", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);

  automation.addEvent(10, 0, 0.5);
  automation.addEvent(5, 1, 0.25);
  automation.applyPendingEvents();

  CHECK(plugin.calls.empty());
  CHECK(plugin.getParameterValue(0) == 0.5);
  CHECK(plugin.getParameterValue(1) == 0.25);
  CHECK(automation.pendingEvents().empty());
}

TEST_CASE("Changes for unknown parameters are ignored", "[automation]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);

  automation.addEvent(10, 7, 0.5);
  CHECK(automation.pendingEvents().empty());
}

TEST_CASE("Changes beyond the queue's capacity apply straight away", "[automation]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);

  for (std::size_t i = 0; i < AutomationProcessor<BlockPlugin>::kEventCapacity; ++i)
  {
    automation.addEvent(1, 0, 0.5);
  }
  automation.addEvent(2, 1, 0.75);

  CHECK(automation.pendingEvents().size() == AutomationProcessor<BlockPlugin>::kEventCapacity);
  CHECK(plugin.getParameterValue(1) == 0.75);
}

TEST_CASE("A ramp that ends where the next one starts reaches its target first", "[automation][ramp]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  // VST3-style points: 0 -> 1 over frames 0..40, then 1 -> 0 over frames 40..60
  automation.addEvent(0, 0, 1.0, 40);
  automation.addEvent(40, 0, 0.0, 20);
  automation.process(block.inputs(), block.outputs());

  // The part starting at frame 40 begins the second ramp from exactly 1.0
  CHECK_THAT(block.output[40], WithinAbs(1.0, 1e-6));
  CHECK_THAT(block.output[63], WithinAbs(0.0, 1e-6));
  CHECK_FALSE(automation.isRamping());
}

TEST_CASE("A ramp on a stepped parameter is a step at the ramp's end", "[automation][ramp]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  automation.addEvent(8, 1, 1.0, 16);
  automation.process(block.inputs(), block.outputs());

  // Split where the ramp starts and where it ends, with no steps in between
  REQUIRE(plugin.calls.size() == 3);
  CHECK(plugin.calls[0].frames == 8);
  CHECK(plugin.calls[1].frames == 16);
  CHECK(plugin.calls[1].steppedValue == 0.0);
  CHECK(plugin.calls[2].frames == 40);
  CHECK(plugin.calls[2].steppedValue == 1.0);
  CHECK_FALSE(automation.isRamping());
}

TEST_CASE("A stepped ramp that outlasts the block steps in the block where it ends", "[automation][ramp]")
{
  SampleAccuratePlugin plugin;
  AutomationProcessor<SampleAccuratePlugin> automation(plugin);
  Block block(64);

  // Ends at frame 128: the start of the third block
  automation.addEvent(0, 1, 1.0, 128);
  automation.process(block.inputs(), block.outputs());
  CHECK(plugin.calls.back().steppedValue == 0.0);
  CHECK(automation.isRamping());

  automation.process(block.inputs(), block.outputs());
  CHECK(plugin.calls.back().steppedValue == 0.0);

  automation.process(block.inputs(), block.outputs());
  CHECK(plugin.calls.back().steppedValue == 1.0);
  CHECK_FALSE(automation.isRamping());
}

TEST_CASE("A plugin that does not opt in gets a stepped ramp's target in the block where it ends", "[automation][ramp]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);
  Block block(64);

  automation.addEvent(0, 1, 1.0, 128);
  automation.process(block.inputs(), block.outputs());
  automation.process(block.inputs(), block.outputs());

  REQUIRE(plugin.calls.size() == 2);
  CHECK(plugin.calls[0].steppedValue == 0.0);
  CHECK(plugin.calls[1].steppedValue == 1.0);
}

TEST_CASE("A plugin that does not opt in advances a ramp only from its offset", "[automation][ramp]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);
  Block block(64);

  // 0 -> 1 over 128 frames from frame 48: 16 frames in by the end of the block
  automation.addEvent(48, 0, 1.0, 128);
  automation.process(block.inputs(), block.outputs());
  CHECK_THAT(plugin.calls[0].value, WithinAbs(0.125, 1e-12));

  automation.process(block.inputs(), block.outputs());
  CHECK_THAT(plugin.calls[1].value, WithinAbs(0.625, 1e-12));
}

TEST_CASE("A plugin that does not opt in follows a ramp up to a later change in the block", "[automation][ramp]")
{
  BlockPlugin plugin;
  AutomationProcessor<BlockPlugin> automation(plugin);
  Block block(64);

  // VST3-style points: 0 -> 1 over frames 0..32, then 1 -> 0 over frames 32..96
  automation.addEvent(0, 0, 1.0, 32);
  automation.addEvent(32, 0, 0.0, 64);
  automation.process(block.inputs(), block.outputs());

  // The second ramp starts from 1.0 and is 32 of 64 frames in at the block end
  CHECK_THAT(plugin.calls[0].value, WithinAbs(0.5, 1e-12));
}
