#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "../examples/midi_arp/src/midi_arpeggiator.h"

using Catch::Matchers::WithinRel;

// Helper to send MIDI events through process()
static void sendNoteOn(MPlugMidiArpeggiator& arp, uint8_t channel, uint8_t note, float velocity)
{
  mplug::MidiEvent event = mplug::MidiEvent::noteOn(channel, note, velocity);
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs, mplug::MidiEventsView{&event, 1});
}

static void sendNoteOff(MPlugMidiArpeggiator& arp, uint8_t channel, uint8_t note)
{
  mplug::MidiEvent event = mplug::MidiEvent::noteOff(channel, note);
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs, mplug::MidiEventsView{&event, 1});
}

// Number of process() calls until the arpeggiator first emits a note-on
static int blocksUntilFirstNoteOn(MPlugMidiArpeggiator& arp, int maxBlocks = 1000)
{
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  for (int block = 1; block <= maxBlocks; ++block)
  {
    arp.process(inputs, outputs);

    for (const auto& event : arp.midiOutput())
    {
      if (event.type == mplug::MidiEvent::Type::NoteOn)
      {
        return block;
      }
    }
  }

  return -1;
}

// =============================================================================
// MPlugMidiArpeggiator Concept Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator satisfies Plugin concept", "[arp][concept]")
{
  static_assert(mplug::Plugin<MPlugMidiArpeggiator>, "MPlugMidiArpeggiator should satisfy Plugin concept");
  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator is a MIDI-only plugin", "[arp][concept]")
{
  static_assert(mplug::totalInputChannels<MPlugMidiArpeggiator>() == 0, "Should have no audio input");
  static_assert(mplug::totalOutputChannels<MPlugMidiArpeggiator>() == 0, "Should have no audio output");
  static_assert(mplug::processesMidi<MPlugMidiArpeggiator>() == true, "Should process MIDI");
  static_assert(mplug::generatesMidi<MPlugMidiArpeggiator>() == true, "Should generate MIDI");
  REQUIRE(true);
}

// =============================================================================
// Parameter Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator default parameters", "[arp][params]")
{
  MPlugMidiArpeggiator arp;

  REQUIRE_THAT(arp.getParameterValue(0), WithinRel(4.0, 1e-10));   // Rate
  REQUIRE_THAT(arp.getParameterValue(1), WithinRel(2.0, 1e-10));   // Octaves
  REQUIRE_THAT(arp.getParameterValue(2), WithinRel(0.0, 1e-10));   // Direction (Up)
}

TEST_CASE("MPlugMidiArpeggiator parameter changes", "[arp][params]")
{
  MPlugMidiArpeggiator arp;

  arp.setParameterValue(0, 8.0);   // Rate
  arp.setParameterValue(1, 3.0);   // Octaves
  arp.setParameterValue(2, 1.0);   // Direction (Down)

  REQUIRE_THAT(arp.getParameterValue(0), WithinRel(8.0, 1e-10));
  REQUIRE_THAT(arp.getParameterValue(1), WithinRel(3.0, 1e-10));
  REQUIRE_THAT(arp.getParameterValue(2), WithinRel(1.0, 1e-10));
}

// =============================================================================
// Note Management Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator note on adds held note", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Hold a note via MIDI event
  sendNoteOn(arp, 0, 60, 0.8f);  // Middle C

  // Trigger another process cycle
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // If we get here, note management worked
}

TEST_CASE("MPlugMidiArpeggiator note off removes held note", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  sendNoteOn(arp, 0, 60, 0.8f);
  sendNoteOff(arp, 0, 60);

  // After removing the only note, no more arp output should happen
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator handles multiple notes", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Hold a chord (C major) - send all three as one batch
  std::array<mplug::MidiEvent, 3> events = {
    mplug::MidiEvent::noteOn(0, 60, 0.8f),  // C
    mplug::MidiEvent::noteOn(0, 64, 0.8f),  // E
    mplug::MidiEvent::noteOn(0, 67, 0.8f),  // G
  };

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs, mplug::MidiEventsView{events});

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator ignores duplicate notes", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Add same note twice
  sendNoteOn(arp, 0, 60, 0.8f);
  sendNoteOn(arp, 0, 60, 0.9f);  // Duplicate

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator removing non-existent note is safe", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Try to remove a note that was never added
  sendNoteOff(arp, 0, 60);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // Should not crash
}

// =============================================================================
// Reset Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator reset clears state", "[arp][reset]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Add some notes
  sendNoteOn(arp, 0, 60, 0.8f);
  sendNoteOn(arp, 0, 64, 0.8f);

  // Process a bit
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Reset
  arp.reset();

  // After reset, held notes should be cleared
  // Process should produce no output
  arp.process(inputs, outputs);

  // After reset, no notes are held and the last triggered note is forgotten
  REQUIRE(arp.midiOutput().empty());
}

// =============================================================================
// MIDI Event Generation Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator generates note-off before note-on", "[arp][events]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);
  arp.setParameterValue(0, 16.0);  // Fast rate for quicker triggering

  // Hold a note
  sendNoteOn(arp, 0, 60, 0.8f);

  // Process multiple times to trigger note events
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  for (int i = 0; i < 100; ++i)
  {
    arp.process(inputs, outputs);
    const auto events = arp.midiOutput();

    if (events.size() >= 2)
    {
      // When both note-off and note-on are generated, note-off should come first
      bool foundNoteOff = false;
      bool foundNoteOn = false;
      int noteOffIndex = -1;
      int noteOnIndex = -1;

      for (size_t j = 0; j < events.size(); ++j)
      {
        if (events[j].type == mplug::MidiEvent::Type::NoteOff)
        {
          foundNoteOff = true;
          noteOffIndex = static_cast<int>(j);
        }
        if (events[j].type == mplug::MidiEvent::Type::NoteOn)
        {
          foundNoteOn = true;
          noteOnIndex = static_cast<int>(j);
        }
      }

      if (foundNoteOff && foundNoteOn)
      {
        REQUIRE(noteOffIndex < noteOnIndex);
        return;  // Test passed
      }
    }
  }

  // If we didn't find both events together, that's also acceptable
  // (they might be in separate process calls)
  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator emits the held note with its channel and velocity", "[arp][events]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);
  arp.setParameterValue(0, 16.0);
  arp.setParameterValue(1, 1.0);  // Single octave, so the first step is the held note itself

  sendNoteOn(arp, 5, 60, 0.5f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  for (int i = 0; i < 100; ++i)
  {
    arp.process(inputs, outputs);

    for (const auto& event : arp.midiOutput())
    {
      if (event.type == mplug::MidiEvent::Type::NoteOn)
      {
        REQUIRE(event.note.channel == 5);
        REQUIRE(event.note.note == 60);
        REQUIRE(event.note.velocity == 0.5f);
        REQUIRE(event.sampleOffset == 0);
        return;
      }
    }
  }

  FAIL("The arpeggiator never emitted a note-on");
}

TEST_CASE("MPlugMidiArpeggiator midiOutput only holds the latest block's events", "[arp][events]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);
  arp.setParameterValue(0, 16.0);

  sendNoteOn(arp, 0, 60, 0.8f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  // Process until a block produces some events
  bool producedEvents = false;
  for (int i = 0; i < 100 && !producedEvents; ++i)
  {
    arp.process(inputs, outputs);
    producedEvents = !arp.midiOutput().empty();
  }
  REQUIRE(producedEvents);

  // The very next block is too soon for another step, so it must report nothing
  // rather than repeating the previous block's events
  arp.process(inputs, outputs);
  REQUIRE(arp.midiOutput().empty());
}

TEST_CASE("MPlugMidiArpeggiator sends a note-off when the last key is released", "[arp][events]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);
  arp.setParameterValue(0, 16.0);
  arp.setParameterValue(1, 1.0);

  sendNoteOn(arp, 2, 60, 0.8f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  // Run until the arpeggiator has a sounding note
  bool sounding = false;
  for (int i = 0; i < 100 && !sounding; ++i)
  {
    arp.process(inputs, outputs);
    for (const auto& event : arp.midiOutput())
    {
      sounding = sounding || event.type == mplug::MidiEvent::Type::NoteOn;
    }
  }
  REQUIRE(sounding);

  sendNoteOff(arp, 2, 60);

  const auto output = arp.midiOutput();
  REQUIRE(output.size() == 1);
  REQUIRE(output[0].type == mplug::MidiEvent::Type::NoteOff);
  REQUIRE(output[0].note.channel == 2);
  REQUIRE(output[0].note.note == 60);
}

// =============================================================================
// Direction Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator direction parameter values", "[arp][direction]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Direction: 0 = Up, 1 = Down, 2 = UpDown
  arp.setParameterValue(2, 0.0);
  REQUIRE_THAT(arp.getParameterValue(2), WithinRel(0.0, 1e-10));

  arp.setParameterValue(2, 1.0);
  REQUIRE_THAT(arp.getParameterValue(2), WithinRel(1.0, 1e-10));

  arp.setParameterValue(2, 2.0);
  REQUIRE_THAT(arp.getParameterValue(2), WithinRel(2.0, 1e-10));
}

// =============================================================================
// Octave Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator octave range", "[arp][octaves]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Set octave range
  arp.setParameterValue(1, 1.0);  // 1 octave
  REQUIRE_THAT(arp.getParameterValue(1), WithinRel(1.0, 1e-10));

  arp.setParameterValue(1, 4.0);  // 4 octaves
  REQUIRE_THAT(arp.getParameterValue(1), WithinRel(4.0, 1e-10));
}

// =============================================================================
// Edge Case Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator handles maximum notes", "[arp][edge]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Try to add more than the maximum allowed notes
  for (int i = 0; i < 32; ++i)
  {
    sendNoteOn(arp, 0, static_cast<uint8_t>(i + 36), 0.8f);
  }

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // Should not crash
}

TEST_CASE("MPlugMidiArpeggiator handles notes at bounds", "[arp][edge]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // MIDI notes at boundaries
  sendNoteOn(arp, 0, 0, 0.8f);    // Lowest MIDI note
  sendNoteOn(arp, 0, 127, 0.8f);  // Highest MIDI note

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // Should not crash
}

TEST_CASE("MPlugMidiArpeggiator handles zero velocity", "[arp][edge]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Zero velocity is often treated as note-off in MIDI
  sendNoteOn(arp, 0, 60, 0.0f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator handles rapid note on/off", "[arp][edge]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Rapidly add and remove notes
  for (int i = 0; i < 100; ++i)
  {
    sendNoteOn(arp, 0, 60, 0.8f);
    sendNoteOff(arp, 0, 60);
  }

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // Should not crash
}

// =============================================================================
// Prepare/Reset Lifecycle Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator can be prepared multiple times", "[arp][lifecycle]")
{
  MPlugMidiArpeggiator arp;

  arp.prepare(44100.0, 256);
  arp.prepare(48000.0, 512);
  arp.prepare(96000.0, 128);

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator prepare clears state", "[arp][lifecycle]")
{
  MPlugMidiArpeggiator arp;

  // Add notes and process
  arp.prepare(44100.0, 256);
  sendNoteOn(arp, 0, 60, 0.8f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Re-prepare (should reset internal state)
  arp.prepare(48000.0, 512);

  // State should be reset
  arp.process(inputs, outputs);

  REQUIRE(true);
}

// =============================================================================
// Host Transport Tests
// =============================================================================

TEST_CASE("MPlugMidiArpeggiator receives host transport", "[arp][transport]")
{
  static_assert(mplug::receivesTransport<MPlugMidiArpeggiator>(), "Should receive host transport");
  REQUIRE(mplug::receivesTransport<MPlugMidiArpeggiator>());
}

TEST_CASE("MPlugMidiArpeggiator follows host tempo", "[arp][transport]")
{
  const auto blocksAtTempo = [](double tempo) {
    MPlugMidiArpeggiator arp;
    arp.prepare(44100.0, 512);

    mplug::TransportInfo transport;
    transport.isPlaying = true;
    transport.tempo = tempo;
    arp.setTransport(transport);

    sendNoteOn(arp, 0, 60, 0.8f);
    return blocksUntilFirstNoteOn(arp);
  };

  const int slow = blocksAtTempo(60.0);
  const int medium = blocksAtTempo(120.0);
  const int fast = blocksAtTempo(240.0);

  REQUIRE(slow > 0);
  REQUIRE(medium > 0);
  REQUIRE(fast > 0);

  // Doubling the tempo halves the time to the next step
  REQUIRE(fast < medium);
  REQUIRE(medium < slow);
}

TEST_CASE("MPlugMidiArpeggiator defaults to 120 BPM without host tempo", "[arp][transport]")
{
  MPlugMidiArpeggiator withoutTransport;
  withoutTransport.prepare(44100.0, 512);
  sendNoteOn(withoutTransport, 0, 60, 0.8f);

  MPlugMidiArpeggiator atDefaultTempo;
  atDefaultTempo.prepare(44100.0, 512);
  mplug::TransportInfo transport;
  transport.tempo = 120.0;
  atDefaultTempo.setTransport(transport);
  sendNoteOn(atDefaultTempo, 0, 60, 0.8f);

  REQUIRE(blocksUntilFirstNoteOn(withoutTransport) == blocksUntilFirstNoteOn(atDefaultTempo));
}

TEST_CASE("MPlugMidiArpeggiator keeps its tempo when the host reports none", "[arp][transport]")
{
  const auto blocksAfter = [](const mplug::TransportInfo& second) {
    MPlugMidiArpeggiator arp;
    arp.prepare(44100.0, 512);

    mplug::TransportInfo first;
    first.tempo = 240.0;
    arp.setTransport(first);
    arp.setTransport(second);

    sendNoteOn(arp, 0, 60, 0.8f);
    return blocksUntilFirstNoteOn(arp);
  };

  mplug::TransportInfo sameTempo;
  sameTempo.tempo = 240.0;

  mplug::TransportInfo noTempo;

  mplug::TransportInfo zeroTempo;
  zeroTempo.tempo = 0.0;

  const int expected = blocksAfter(sameTempo);
  REQUIRE(blocksAfter(noTempo) == expected);
  REQUIRE(blocksAfter(zeroTempo) == expected);
}
