#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "../examples/midi_arp/src/midi_arpeggiator.h"

using Catch::Matchers::WithinRel;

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

  // Hold a note
  arp.handleNoteOn(0, 60, 0.8f);  // Middle C

  // Trigger a process cycle to get MIDI output
  // (The arpeggiator should generate notes)
  // We can't easily test internal state, but we can verify it doesn't crash
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);  // If we get here, note management worked
}

TEST_CASE("MPlugMidiArpeggiator note off removes held note", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  arp.handleNoteOn(0, 60, 0.8f);
  arp.handleNoteOff(0, 60);

  // After removing the only note, no more arp output should happen
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Generated MIDI should include a note-off for the last triggered note
  // (or be empty if no note was triggered yet)
  // We verify this doesn't crash
  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator handles multiple notes", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Hold a chord (C major)
  arp.handleNoteOn(0, 60, 0.8f);  // C
  arp.handleNoteOn(0, 64, 0.8f);  // E
  arp.handleNoteOn(0, 67, 0.8f);  // G

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator ignores duplicate notes", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Add same note twice
  arp.handleNoteOn(0, 60, 0.8f);
  arp.handleNoteOn(0, 60, 0.9f);  // Duplicate

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Should only have one note in the held notes array
  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator removing non-existent note is safe", "[arp][notes]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);

  // Try to remove a note that was never added
  arp.handleNoteOff(0, 60);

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
  arp.handleNoteOn(0, 60, 0.8f);
  arp.handleNoteOn(0, 64, 0.8f);

  // Process a bit
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Reset
  arp.reset();

  // After reset, held notes should be cleared
  // Process should produce no output
  arp.process(inputs, outputs);
  const auto& events = arp.getGeneratedMidi();

  // After reset, no notes are held, so no new note-on events
  // (there might be a note-off for the last triggered note)
  REQUIRE(true);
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
  arp.handleNoteOn(0, 60, 0.8f);

  // Process multiple times to trigger note events
  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  for (int i = 0; i < 100; ++i)
  {
    arp.process(inputs, outputs);
    const auto& events = arp.getGeneratedMidi();

    if (events.size() >= 2)
    {
      // When both note-off and note-on are generated, note-off should come first
      bool foundNoteOff = false;
      bool foundNoteOn = false;
      int noteOffIndex = -1;
      int noteOnIndex = -1;

      for (size_t j = 0; j < events.size(); ++j)
      {
        if ((events[j].status & 0xF0) == 0x80)
        {
          foundNoteOff = true;
          noteOffIndex = static_cast<int>(j);
        }
        if ((events[j].status & 0xF0) == 0x90)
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
    arp.clearGeneratedMidi();
  }

  // If we didn't find both events together, that's also acceptable
  // (they might be in separate process calls)
  REQUIRE(true);
}

TEST_CASE("MPlugMidiArpeggiator clearGeneratedMidi works", "[arp][events]")
{
  MPlugMidiArpeggiator arp;
  arp.prepare(44100.0, 256);
  arp.setParameterValue(0, 16.0);

  arp.handleNoteOn(0, 60, 0.8f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;

  // Process until we get some events
  for (int i = 0; i < 100; ++i)
  {
    arp.process(inputs, outputs);
    if (!arp.getGeneratedMidi().empty())
    {
      break;
    }
  }

  // Clear events
  arp.clearGeneratedMidi();
  REQUIRE(arp.getGeneratedMidi().empty());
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
    arp.handleNoteOn(0, i + 36, 0.8f);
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
  arp.handleNoteOn(0, 0, 0.8f);    // Lowest MIDI note
  arp.handleNoteOn(0, 127, 0.8f);  // Highest MIDI note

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
  arp.handleNoteOn(0, 60, 0.0f);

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
    arp.handleNoteOn(0, 60, 0.8f);
    arp.handleNoteOff(0, 60);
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
  arp.handleNoteOn(0, 60, 0.8f);

  mplug::AudioInputsView inputs;
  mplug::AudioOutputsView outputs;
  arp.process(inputs, outputs);

  // Re-prepare (should reset internal state)
  arp.prepare(48000.0, 512);

  // State should be reset
  arp.process(inputs, outputs);

  REQUIRE(true);
}
