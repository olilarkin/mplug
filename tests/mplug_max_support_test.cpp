#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <mplug/mplug.h>

#include "mplug_gain.h"
#include "mplug_max_help_patcher.h"
#include "mplug_synth.h"
#include "mplug_max_support.h"
#include "mplug_mono_stereo.h"
#include "midi_arpeggiator.h"
#include "multichannel_gain.h"
#include "sidechain_compressor.h"

#include <array>
#include <string_view>

using Catch::Matchers::WithinAbs;
using Catch::Matchers::Equals;
using namespace mplug;

namespace
{

struct DuplicateParamNamesPlugin
{
  static constexpr std::string_view name() { return "Duplicate Param Names"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 3; }

  static constexpr ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<ParameterInfo, 3> params = {{
      {"Env to Filter", "Env", 0.0, 100.0, 50.0, ParameterFlags::Automatable, ParameterUnit::Percent},
      {"Env to Filter", "Env", 0.0, 100.0, 25.0, ParameterFlags::Automatable, ParameterUnit::Percent},
      {"123 Start", "123", 0.0, 1.0, 0.0, ParameterFlags::Automatable, ParameterUnit::Generic}
    }};
    return params[index];
  }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

static_assert(Plugin<DuplicateParamNamesPlugin>);

struct HiddenParamHelpPlugin
{
  static constexpr std::string_view name() { return "Hidden Param Help"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 2; }

  static constexpr ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<ParameterInfo, 2> params = {{
      {"Visible", "Visible", 0.0, 1.0, 0.5, ParameterFlags::Automatable, ParameterUnit::Percent},
      {"Hidden Param", "Hidden", 0.0, 1.0, 0.0, ParameterFlags::Hidden, ParameterUnit::Generic}
    }};
    return params[index];
  }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

static_assert(Plugin<HiddenParamHelpPlugin>);

} // namespace

TEST_CASE("sanitizeParameterName normalizes Max attribute names", "[max][support]")
{
  REQUIRE(max::sanitizeParameterName("Env to Filter") == "env_to_filter");
  REQUIRE(max::sanitizeParameterName("  Filter/Cutoff!! ") == "filter_cutoff");
  REQUIRE(max::sanitizeParameterName("123 Start") == "param_123_start");
}

TEST_CASE("deriveDefaultObjectName keeps plugin id tail and adds tilde", "[max][support]")
{
  REQUIRE(max::deriveDefaultObjectName("com.mplug.gain") == "mplug.gain~");
  REQUIRE(max::deriveDefaultObjectName("mplug.synth") == "synth~");
  REQUIRE(max::makeClassIdentifier("mplug.gain~") == "mplug_gain_tilde");
}

TEST_CASE("buildParameterBindings uniquifies sanitized attribute names", "[max][support]")
{
  const auto bindings = max::buildParameterBindings<DuplicateParamNamesPlugin>();
  REQUIRE(bindings.size() == 3);
  REQUIRE(bindings[0].attributeName == "env_to_filter");
  REQUIRE(bindings[1].attributeName == "env_to_filter_2");
  REQUIRE(bindings[2].attributeName == "param_123_start");
}

TEST_CASE("flattenInputBuses preserves bus order and channel offsets", "[max][support]")
{
  const auto buses = max::flattenInputBuses<MPlugSidechainCompressor>();
  REQUIRE(buses.size() == 2);

  REQUIRE(buses[0].busIndex == 0);
  REQUIRE(buses[0].firstChannel == 0);
  REQUIRE(buses[0].channelCount == 2);
  REQUIRE(buses[0].optional == false);
  REQUIRE(buses[0].name == "Main");

  REQUIRE(buses[1].busIndex == 1);
  REQUIRE(buses[1].firstChannel == 2);
  REQUIRE(buses[1].channelCount == 2);
  REQUIRE(buses[1].optional == true);
  REQUIRE(buses[1].name == "Sidechain");
}

TEST_CASE("maxSupportStatus rejects unsupported plugin topologies", "[max][support]")
{
  REQUIRE(max::maxSupportStatus<MPlugGain>().supported);
  REQUIRE(max::maxSupportStatus<MPlugSynth>().supported);
  REQUIRE_FALSE(max::maxSupportStatus<MPlugMultiChannelGain>().supported);
  REQUIRE(max::maxSupportStatus<MPlugMultiChannelGain>().issue == max::MaxSupportIssue::FlexibleChannels);
  REQUIRE_FALSE(max::maxSupportStatus<MPlugMidiArpeggiator>().supported);
  REQUIRE(max::maxSupportStatus<MPlugMidiArpeggiator>().issue == max::MaxSupportIssue::NoAudioOutput);
}

TEST_CASE("parseMidiBytes converts raw MIDI to mplug events", "[max][midi]")
{
  SECTION("note on")
  {
    const std::array<uint8_t, 3> midi = {0x90, 60, 100};
    const auto event = max::parseMidiBytes(midi);
    REQUIRE(event.has_value());
    REQUIRE(event->type == MidiEvent::Type::NoteOn);
    REQUIRE(event->note.channel == 0);
    REQUIRE(event->note.note == 60);
    REQUIRE_THAT(event->note.velocity, WithinAbs(100.0f / 127.0f, 0.0001f));
  }

  SECTION("note on with zero velocity becomes note off")
  {
    const std::array<uint8_t, 3> midi = {0x91, 64, 0};
    const auto event = max::parseMidiBytes(midi);
    REQUIRE(event.has_value());
    REQUIRE(event->type == MidiEvent::Type::NoteOff);
    REQUIRE(event->note.channel == 1);
    REQUIRE(event->note.note == 64);
  }

  SECTION("control change")
  {
    const std::array<uint8_t, 3> midi = {0xB2, 74, 96};
    const auto event = max::parseMidiBytes(midi);
    REQUIRE(event.has_value());
    REQUIRE(event->type == MidiEvent::Type::ControlChange);
    REQUIRE(event->control.channel == 2);
    REQUIRE(event->control.controller == 74);
    REQUIRE_THAT(event->control.value, WithinAbs(96.0f / 127.0f, 0.0001f));
  }

  SECTION("pitch bend")
  {
    const std::array<uint8_t, 3> midi = {0xE0, 0x00, 0x40};
    const auto event = max::parseMidiBytes(midi);
    REQUIRE(event.has_value());
    REQUIRE(event->type == MidiEvent::Type::PitchBend);
    REQUIRE_THAT(event->pitchBend.value, WithinAbs(0.0f, 0.0001f));
  }

  SECTION("system messages are ignored")
  {
    const std::array<uint8_t, 1> midi = {0xF8};
    REQUIRE_FALSE(max::parseMidiBytes(midi).has_value());
  }
}

TEST_CASE("makeParameterDescription uses the shared parameter display strings", "[max][help]")
{
  const ParameterInfo info{.name = "Gain", .minValue = -60.0, .maxValue = 12.0, .defaultValue = 0.0, .unit = ParameterUnit::Decibels};

  REQUIRE(max::makeParameterDescription(info) == "Range -60.0 dB to 12.0 dB, default 0.0 dB");
}

TEST_CASE("buildHelpPatcherJson emits a minimal Max help patch for visible parameters", "[max][help]")
{
  const auto json = max::buildHelpPatcherJson<MPlugGain>("mplug.gain~");

  REQUIRE(json.find("\"text\": \"mplug.gain~\"") != std::string::npos);
  REQUIRE(json.find("\"maxclass\": \"attrui\"") != std::string::npos);
  REQUIRE(json.find("\"attr\": \"gain\"") != std::string::npos);
  REQUIRE(json.find("default 0.0 dB") != std::string::npos);
  REQUIRE(json.find("\"destination\": [ \"obj-2\", 0 ]") != std::string::npos);
}

TEST_CASE("buildHelpPatcherJson omits hidden parameters from generated help patchers", "[max][help]")
{
  const auto json = max::buildHelpPatcherJson<HiddenParamHelpPlugin>("hidden.help~");

  REQUIRE(json.find("\"attr\": \"visible\"") != std::string::npos);
  REQUIRE(json.find("\"attr\": \"hidden_param\"") == std::string::npos);
}
