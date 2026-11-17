#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <mplug/mplug_plugin.h>

#include "mplug_clap_transport.h"

using namespace mplug;
using Catch::Matchers::WithinAbs;

// =============================================================================
// Mock Plugins
// =============================================================================

class MockPluginWithoutTransport
{
public:
  static constexpr std::string_view name() { return "Mock Without Transport"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 0; }
  static constexpr ParameterInfo parameterInfo(std::size_t) { return {}; }

  void prepare(double, int) {}
  void reset() {}
  void process(AudioInputsView, AudioOutputsView) noexcept {}
  double getParameterValue(std::size_t) const { return 0.0; }
  void setParameterValue(std::size_t, double) {}
};

class MockPluginWithTransport : public MockPluginWithoutTransport
{
public:
  void setTransport(const TransportInfo& transport) noexcept { mTransport = transport; }

  TransportInfo mTransport;
};

static_assert(Plugin<MockPluginWithoutTransport>);
static_assert(Plugin<MockPluginWithTransport>);

// =============================================================================
// receivesTransport
// =============================================================================

TEST_CASE("receivesTransport returns false for plugin without setTransport", "[transport][plugin]")
{
  static_assert(!receivesTransport<MockPluginWithoutTransport>());
  REQUIRE_FALSE(receivesTransport<MockPluginWithoutTransport>());
}

TEST_CASE("receivesTransport returns true for plugin with setTransport", "[transport][plugin]")
{
  static_assert(receivesTransport<MockPluginWithTransport>());
  REQUIRE(receivesTransport<MockPluginWithTransport>());
}

// =============================================================================
// TransportInfo
// =============================================================================

TEST_CASE("TransportInfo defaults to stopped with nothing reported", "[transport][types]")
{
  constexpr TransportInfo info;

  REQUIRE_FALSE(info.isPlaying);
  REQUIRE_FALSE(info.isRecording);
  REQUIRE_FALSE(info.isLooping);
  REQUIRE_FALSE(info.tempo.has_value());
  REQUIRE_FALSE(info.timeSignature.has_value());
  REQUIRE_FALSE(info.positionBeats.has_value());
  REQUIRE_FALSE(info.barStartBeats.has_value());
  REQUIRE_FALSE(info.positionSeconds.has_value());
  REQUIRE_FALSE(info.positionSamples.has_value());
  REQUIRE_FALSE(info.loopStartBeats.has_value());
  REQUIRE_FALSE(info.loopEndBeats.has_value());
}

TEST_CASE("TransportInfo samplesPerBeat follows tempo and sample rate", "[transport][types]")
{
  TransportInfo info;
  REQUIRE_FALSE(info.samplesPerBeat(48000.0).has_value());

  info.tempo = 120.0;
  REQUIRE_THAT(*info.samplesPerBeat(48000.0), WithinAbs(24000.0, 1e-9));

  info.tempo = 60.0;
  REQUIRE_THAT(*info.samplesPerBeat(44100.0), WithinAbs(44100.0, 1e-9));
}

TEST_CASE("TransportInfo samplesPerBeat rejects a non-positive tempo", "[transport][types]")
{
  TransportInfo info;
  info.tempo = 0.0;
  REQUIRE_FALSE(info.samplesPerBeat(48000.0).has_value());

  info.tempo = -10.0;
  REQUIRE_FALSE(info.samplesPerBeat(48000.0).has_value());
}

TEST_CASE("TimeSignature bar length in quarter notes", "[transport][types]")
{
  static_assert(TimeSignature{}.quarterNotesPerBar() == 4.0);
  REQUIRE_THAT((TimeSignature{3, 4}.quarterNotesPerBar()), WithinAbs(3.0, 1e-12));
  REQUIRE_THAT((TimeSignature{6, 8}.quarterNotesPerBar()), WithinAbs(3.0, 1e-12));
  REQUIRE_THAT((TimeSignature{7, 8}.quarterNotesPerBar()), WithinAbs(3.5, 1e-12));
  REQUIRE_THAT((TimeSignature{4, 0}.quarterNotesPerBar()), WithinAbs(0.0, 1e-12));
}

// =============================================================================
// CLAP transport conversion (shared by the CLAP and WCLAP wrappers)
// =============================================================================

static clap_beattime toBeatTime(double beats) { return static_cast<clap_beattime>(beats * static_cast<double>(CLAP_BEATTIME_FACTOR)); }

static clap_sectime toSecTime(double seconds) { return static_cast<clap_sectime>(seconds * static_cast<double>(CLAP_SECTIME_FACTOR)); }

TEST_CASE("CLAP null transport converts to an empty TransportInfo", "[transport][clap]")
{
  const auto info = clap::makeTransportInfo(nullptr, 48000.0);

  REQUIRE_FALSE(info.isPlaying);
  REQUIRE_FALSE(info.tempo.has_value());
  REQUIRE_FALSE(info.positionBeats.has_value());
  REQUIRE_FALSE(info.positionSamples.has_value());
}

TEST_CASE("CLAP transport with everything valid converts every field", "[transport][clap]")
{
  clap_event_transport transport{};
  transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_SECONDS_TIMELINE | CLAP_TRANSPORT_HAS_TIME_SIGNATURE | CLAP_TRANSPORT_IS_PLAYING
                    | CLAP_TRANSPORT_IS_RECORDING | CLAP_TRANSPORT_IS_LOOP_ACTIVE;
  transport.tempo = 140.0;
  transport.tsig_num = 6;
  transport.tsig_denom = 8;
  transport.song_pos_beats = toBeatTime(9.5);
  transport.bar_start = toBeatTime(9.0);
  transport.loop_start_beats = toBeatTime(4.0);
  transport.loop_end_beats = toBeatTime(12.0);
  transport.song_pos_seconds = toSecTime(2.5);

  const auto info = clap::makeTransportInfo(&transport, 48000.0);

  REQUIRE(info.isPlaying);
  REQUIRE(info.isRecording);
  REQUIRE(info.isLooping);
  REQUIRE_THAT(*info.tempo, WithinAbs(140.0, 1e-12));
  REQUIRE(*info.timeSignature == TimeSignature{6, 8});
  REQUIRE_THAT(*info.positionBeats, WithinAbs(9.5, 1e-9));
  REQUIRE_THAT(*info.barStartBeats, WithinAbs(9.0, 1e-9));
  REQUIRE_THAT(*info.loopStartBeats, WithinAbs(4.0, 1e-9));
  REQUIRE_THAT(*info.loopEndBeats, WithinAbs(12.0, 1e-9));
  REQUIRE_THAT(*info.positionSeconds, WithinAbs(2.5, 1e-9));
  REQUIRE(*info.positionSamples == 120000);
}

TEST_CASE("CLAP transport only reports the fields the host flags as valid", "[transport][clap]")
{
  // Values are present in the struct but not flagged, so they must be ignored
  clap_event_transport transport{};
  transport.flags = CLAP_TRANSPORT_HAS_TEMPO;
  transport.tempo = 97.0;
  transport.tsig_num = 3;
  transport.tsig_denom = 4;
  transport.song_pos_beats = toBeatTime(16.0);
  transport.song_pos_seconds = toSecTime(8.0);

  const auto info = clap::makeTransportInfo(&transport, 48000.0);

  REQUIRE_FALSE(info.isPlaying);
  REQUIRE_FALSE(info.isRecording);
  REQUIRE_FALSE(info.isLooping);
  REQUIRE_THAT(*info.tempo, WithinAbs(97.0, 1e-12));
  REQUIRE_FALSE(info.timeSignature.has_value());
  REQUIRE_FALSE(info.positionBeats.has_value());
  REQUIRE_FALSE(info.barStartBeats.has_value());
  REQUIRE_FALSE(info.loopStartBeats.has_value());
  REQUIRE_FALSE(info.positionSeconds.has_value());
  REQUIRE_FALSE(info.positionSamples.has_value());
}

TEST_CASE("CLAP transport handles pre-roll (negative) positions", "[transport][clap]")
{
  clap_event_transport transport{};
  transport.flags = CLAP_TRANSPORT_HAS_BEATS_TIMELINE | CLAP_TRANSPORT_HAS_SECONDS_TIMELINE;
  transport.song_pos_beats = toBeatTime(-2.0);
  transport.song_pos_seconds = toSecTime(-1.0);

  const auto info = clap::makeTransportInfo(&transport, 44100.0);

  REQUIRE_THAT(*info.positionBeats, WithinAbs(-2.0, 1e-9));
  REQUIRE_THAT(*info.positionSeconds, WithinAbs(-1.0, 1e-9));
  REQUIRE(*info.positionSamples == -44100);
}

TEST_CASE("Plugin receives the converted transport through setTransport", "[transport][plugin]")
{
  clap_event_transport transport{};
  transport.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING;
  transport.tempo = 174.0;

  MockPluginWithTransport plugin;
  plugin.setTransport(clap::makeTransportInfo(&transport, 48000.0));

  REQUIRE(plugin.mTransport.isPlaying);
  REQUIRE_THAT(*plugin.mTransport.tempo, WithinAbs(174.0, 1e-12));
}
