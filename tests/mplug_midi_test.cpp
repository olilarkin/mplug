#include <catch2/catch_test_macros.hpp>

#include <mplug/mplug_midi.h>
#include <mplug/mplug_plugin.h>

#include "mplug_clap_midi.h"

#include <array>
#include <cstring>
#include <vector>

using namespace mplug;

// =============================================================================
// toMidiBytes
// =============================================================================

TEST_CASE("toMidiBytes encodes note on", "[midi][bytes]")
{
  const auto bytes = toMidiBytes(MidiEvent::noteOn(2, 60, 1.0f));

  REQUIRE(bytes.size == 3);
  REQUIRE(bytes.data[0] == 0x92);
  REQUIRE(bytes.data[1] == 60);
  REQUIRE(bytes.data[2] == 127);
}

TEST_CASE("toMidiBytes rounds note on velocity to the nearest step", "[midi][bytes]")
{
  REQUIRE(toMidiBytes(MidiEvent::noteOn(0, 60, 0.5f)).data[2] == 64);
  REQUIRE(toMidiBytes(MidiEvent::noteOn(0, 60, 100.0f / 127.0f)).data[2] == 100);
}

TEST_CASE("toMidiBytes never turns a quiet note on into a note off", "[midi][bytes]")
{
  // 0.001 rounds to velocity 0, which on the wire would mean note off
  REQUIRE(toMidiBytes(MidiEvent::noteOn(0, 60, 0.001f)).data[2] == 1);

  // An explicit zero velocity is passed through unchanged
  REQUIRE(toMidiBytes(MidiEvent::noteOn(0, 60, 0.0f)).data[2] == 0);
}

TEST_CASE("toMidiBytes encodes note off", "[midi][bytes]")
{
  const auto bytes = toMidiBytes(MidiEvent::noteOff(15, 127, 0.0f));

  REQUIRE(bytes.size == 3);
  REQUIRE(bytes.data[0] == 0x8F);
  REQUIRE(bytes.data[1] == 127);
  REQUIRE(bytes.data[2] == 0);
}

TEST_CASE("toMidiBytes encodes control change", "[midi][bytes]")
{
  const auto bytes = toMidiBytes(MidiEvent::controlChange(1, 74, 1.0f));

  REQUIRE(bytes.size == 3);
  REQUIRE(bytes.data[0] == 0xB1);
  REQUIRE(bytes.data[1] == 74);
  REQUIRE(bytes.data[2] == 127);
}

TEST_CASE("toMidiBytes encodes pitch bend as 14 bits, LSB first", "[midi][bytes]")
{
  const auto centre = toMidiBytes(MidiEvent::pitchBendEvent(0, 0.0f));
  REQUIRE(centre.size == 3);
  REQUIRE(centre.data[0] == 0xE0);
  REQUIRE(centre.data[1] == 0x00);
  REQUIRE(centre.data[2] == 0x40); // 8192

  const auto down = toMidiBytes(MidiEvent::pitchBendEvent(3, -1.0f));
  REQUIRE(down.data[0] == 0xE3);
  REQUIRE(down.data[1] == 0x00);
  REQUIRE(down.data[2] == 0x00); // 0

  const auto up = toMidiBytes(MidiEvent::pitchBendEvent(0, 1.0f));
  REQUIRE(up.data[1] == 0x7F);
  REQUIRE(up.data[2] == 0x7F); // 16383
}

TEST_CASE("toMidiBytes encodes polyphonic aftertouch", "[midi][bytes]")
{
  const auto bytes = toMidiBytes(MidiEvent::aftertouchEvent(4, 64, 1.0f));

  REQUIRE(bytes.size == 3);
  REQUIRE(bytes.data[0] == 0xA4);
  REQUIRE(bytes.data[1] == 64);
  REQUIRE(bytes.data[2] == 127);
}

TEST_CASE("toMidiBytes encodes channel pressure as a two-byte message", "[midi][bytes]")
{
  const auto bytes = toMidiBytes(MidiEvent::channelPressureEvent(5, 1.0f));

  REQUIRE(bytes.size == 2);
  REQUIRE(bytes.data[0] == 0xD5);
  REQUIRE(bytes.data[1] == 127);
}

TEST_CASE("toMidiBytes keeps out-of-range values inside MIDI's limits", "[midi][bytes]")
{
  // Values above 1 / below 0 clamp; channel and note are masked to their bit widths
  const auto loud = toMidiBytes(MidiEvent::noteOn(0x1F, 0xFF, 2.0f));
  REQUIRE(loud.data[0] == 0x9F);
  REQUIRE(loud.data[1] == 0x7F);
  REQUIRE(loud.data[2] == 127);

  REQUIRE(toMidiBytes(MidiEvent::controlChange(0, 1, -1.0f)).data[2] == 0);

  const auto bend = toMidiBytes(MidiEvent::pitchBendEvent(0, 5.0f));
  REQUIRE(bend.data[1] == 0x7F);
  REQUIRE(bend.data[2] == 0x7F);
}

TEST_CASE("clampSampleOffset keeps offsets inside the block", "[midi][offset]")
{
  REQUIRE(clampSampleOffset(0, 512) == 0);
  REQUIRE(clampSampleOffset(100, 512) == 100);
  REQUIRE(clampSampleOffset(511, 512) == 511);
  REQUIRE(clampSampleOffset(512, 512) == 511);
  REQUIRE(clampSampleOffset(100000, 512) == 511);
  REQUIRE(clampSampleOffset(-5, 512) == 0);
  REQUIRE(clampSampleOffset(10, 0) == 0);
}

// =============================================================================
// generatesMidi
// =============================================================================

class MockMidiGenerator
{
public:
  static constexpr std::string_view name() { return "Mock MIDI Generator"; }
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

  MidiEventsView midiOutput() const noexcept { return mOutput; }

  std::vector<MidiEvent> mOutput;
};

static_assert(Plugin<MockMidiGenerator>);
static_assert(generatesMidi<MockMidiGenerator>());

TEST_CASE("A MIDI-generating plugin exposes its events through midiOutput", "[midi][plugin]")
{
  MockMidiGenerator plugin;
  REQUIRE(plugin.midiOutput().empty());

  plugin.mOutput.push_back(MidiEvent::noteOn(0, 60, 0.8f, 12));

  const auto output = plugin.midiOutput();
  REQUIRE(output.size() == 1);
  REQUIRE(output[0].type == MidiEvent::Type::NoteOn);
  REQUIRE(output[0].sampleOffset == 12);
}

// =============================================================================
// CLAP MIDI output (shared by the CLAP and WCLAP wrappers)
// =============================================================================

namespace
{

// A minimal host output queue that copies every pushed event
struct CapturedEvents
{
  CapturedEvents()
  {
    queue.ctx = this;
    queue.try_push = [](const clap_output_events* list, const clap_event_header* header) -> bool {
      auto* self = static_cast<CapturedEvents*>(list->ctx);
      std::vector<uint8_t> copy(header->size);
      std::memcpy(copy.data(), header, header->size);
      self->events.push_back(std::move(copy));
      return true;
    };
  }

  const clap_event_header* header(std::size_t index) const { return reinterpret_cast<const clap_event_header*>(events[index].data()); }

  template <typename EventType>
  const EventType* as(std::size_t index) const
  {
    return reinterpret_cast<const EventType*>(events[index].data());
  }

  clap_output_events queue{};
  std::vector<std::vector<uint8_t>> events;
};

} // namespace

TEST_CASE("CLAP MIDI output tolerates a missing output queue", "[midi][clap]")
{
  const std::array<MidiEvent, 1> events = {MidiEvent::noteOn(0, 60, 0.8f)};
  clap::pushMidiOutput(nullptr, events, 512);
  REQUIRE(true);
}

TEST_CASE("CLAP MIDI output pushes nothing for an empty event list", "[midi][clap]")
{
  CapturedEvents captured;
  clap::pushMidiOutput(&captured.queue, {}, 512);
  REQUIRE(captured.events.empty());
}

TEST_CASE("CLAP MIDI output sends notes as CLAP note events", "[midi][clap]")
{
  CapturedEvents captured;
  const std::array<MidiEvent, 2> events = {MidiEvent::noteOn(3, 64, 0.75f, 10), MidiEvent::noteOff(3, 64, 0.0f, 200)};

  clap::pushMidiOutput(&captured.queue, events, 512);

  REQUIRE(captured.events.size() == 2);

  const auto* noteOn = captured.as<clap_event_note>(0);
  REQUIRE(noteOn->header.size == sizeof(clap_event_note));
  REQUIRE(noteOn->header.type == CLAP_EVENT_NOTE_ON);
  REQUIRE(noteOn->header.space_id == CLAP_CORE_EVENT_SPACE_ID);
  REQUIRE(noteOn->header.time == 10);
  REQUIRE(noteOn->note_id == -1);
  REQUIRE(noteOn->port_index == 0);
  REQUIRE(noteOn->channel == 3);
  REQUIRE(noteOn->key == 64);
  REQUIRE(noteOn->velocity == 0.75);

  const auto* noteOff = captured.as<clap_event_note>(1);
  REQUIRE(noteOff->header.type == CLAP_EVENT_NOTE_OFF);
  REQUIRE(noteOff->header.time == 200);
  REQUIRE(noteOff->key == 64);
}

TEST_CASE("CLAP MIDI output sends other messages as raw MIDI", "[midi][clap]")
{
  CapturedEvents captured;
  const std::array<MidiEvent, 3> events = {
    MidiEvent::controlChange(1, 74, 1.0f, 0),
    MidiEvent::pitchBendEvent(1, 0.0f, 5),
    MidiEvent::channelPressureEvent(1, 1.0f, 9),
  };

  clap::pushMidiOutput(&captured.queue, events, 512);

  REQUIRE(captured.events.size() == 3);

  const auto* controlChange = captured.as<clap_event_midi>(0);
  REQUIRE(controlChange->header.size == sizeof(clap_event_midi));
  REQUIRE(controlChange->header.type == CLAP_EVENT_MIDI);
  REQUIRE(controlChange->port_index == 0);
  REQUIRE(controlChange->data[0] == 0xB1);
  REQUIRE(controlChange->data[1] == 74);
  REQUIRE(controlChange->data[2] == 127);

  const auto* pitchBend = captured.as<clap_event_midi>(1);
  REQUIRE(pitchBend->header.time == 5);
  REQUIRE(pitchBend->data[0] == 0xE1);
  REQUIRE(pitchBend->data[1] == 0x00);
  REQUIRE(pitchBend->data[2] == 0x40);

  const auto* pressure = captured.as<clap_event_midi>(2);
  REQUIRE(pressure->header.time == 9);
  REQUIRE(pressure->data[0] == 0xD1);
  REQUIRE(pressure->data[1] == 127);
  REQUIRE(pressure->data[2] == 0);
}

TEST_CASE("CLAP MIDI output clamps event times into the block", "[midi][clap]")
{
  CapturedEvents captured;
  const std::array<MidiEvent, 2> events = {MidiEvent::noteOn(0, 60, 0.8f, -3), MidiEvent::noteOff(0, 60, 0.0f, 4096)};

  clap::pushMidiOutput(&captured.queue, events, 256);

  REQUIRE(captured.events.size() == 2);
  REQUIRE(captured.header(0)->time == 0);
  REQUIRE(captured.header(1)->time == 255);
}

TEST_CASE("CLAP MIDI output sends notes as raw MIDI when the host only takes MIDI", "[midi][clap]")
{
  CapturedEvents captured;
  const std::array<MidiEvent, 2> events = {MidiEvent::noteOn(3, 64, 1.0f, 10), MidiEvent::noteOff(3, 64, 0.0f, 200)};

  clap::pushMidiOutput(&captured.queue, events, 512, true);

  REQUIRE(captured.events.size() == 2);

  const auto* noteOn = captured.as<clap_event_midi>(0);
  REQUIRE(noteOn->header.size == sizeof(clap_event_midi));
  REQUIRE(noteOn->header.type == CLAP_EVENT_MIDI);
  REQUIRE(noteOn->header.time == 10);
  REQUIRE(noteOn->data[0] == 0x93);
  REQUIRE(noteOn->data[1] == 64);
  REQUIRE(noteOn->data[2] == 127);

  const auto* noteOff = captured.as<clap_event_midi>(1);
  REQUIRE(noteOff->header.type == CLAP_EVENT_MIDI);
  REQUIRE(noteOff->header.time == 200);
  REQUIRE(noteOff->data[0] == 0x83);
  REQUIRE(noteOff->data[1] == 64);
}

namespace
{

// A minimal host that optionally implements the note ports extension
struct FakeHost
{
  explicit FakeHost(bool hasNotePorts, uint32_t dialects = 0)
    : supportsNotePorts(hasNotePorts)
    , supportedDialects(dialects)
  {
    host.host_data = this;
    host.get_extension = [](const clap_host* h, const char* id) -> const void* {
      const auto* self = static_cast<const FakeHost*>(h->host_data);
      if (self->supportsNotePorts && std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0)
      {
        return &self->notePorts;
      }
      return nullptr;
    };
    notePorts.supported_dialects = [](const clap_host* h) -> uint32_t { return static_cast<const FakeHost*>(h->host_data)->supportedDialects; };
  }

  clap_host host{};
  clap_host_note_ports notePorts{};
  bool supportsNotePorts;
  uint32_t supportedDialects;
};

bool needsNotesAsMidi(bool hasNotePorts, uint32_t dialects = 0)
{
  const FakeHost fake(hasNotePorts, dialects);
  return clap::hostNeedsNotesAsMidi(&fake.host);
}

} // namespace

TEST_CASE("CLAP hosts get MIDI notes only when they take MIDI but not CLAP notes", "[midi][clap]")
{
  REQUIRE_FALSE(clap::hostNeedsNotesAsMidi(nullptr));

  // No note ports extension: keep the preferred CLAP dialect
  REQUIRE_FALSE(needsNotesAsMidi(false));

  REQUIRE_FALSE(needsNotesAsMidi(true, CLAP_NOTE_DIALECT_CLAP));
  REQUIRE_FALSE(needsNotesAsMidi(true, CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI));
  REQUIRE_FALSE(needsNotesAsMidi(true, 0));

  REQUIRE(needsNotesAsMidi(true, CLAP_NOTE_DIALECT_MIDI));
  REQUIRE(needsNotesAsMidi(true, CLAP_NOTE_DIALECT_MIDI | CLAP_NOTE_DIALECT_MIDI_MPE));
}
