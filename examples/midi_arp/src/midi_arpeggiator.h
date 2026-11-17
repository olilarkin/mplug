#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

/// MPlugMidiArpeggiator - A simple MIDI arpeggiator
/// Demonstrates MIDI-only plugin (aumi) with no audio I/O
class MPlugMidiArpeggiator
{
public:
  static constexpr std::string_view name() { return "MPlugMidiArpeggiator"; }

  // No audio I/O (MIDI-only plugin)
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 0; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {};
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {};
  }

  // MIDI capabilities
  static constexpr bool processesMidi() { return true; }
  static constexpr bool generatesMidi() { return true; }

  static constexpr std::size_t parameterCount() { return 3; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 3> params = {{
      {"Rate", "Rate", 1.0, 16.0, 4.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Generic},
      {"Octaves", "Oct", 1.0, 4.0, 2.0, mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped, mplug::ParameterUnit::Generic},
      {"Direction", "Dir", 0.0, 2.0, 0.0, mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped, mplug::ParameterUnit::Generic}
    }};
    return params[index];
  }

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing with MIDI
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept;

  // Non-MIDI process for compatibility (required by Plugin concept)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    process(inputs, outputs, mplug::MidiEventsView{});
  }

  // Follow the host tempo. Called by the format wrapper before each process();
  // hosts that report no tempo leave the arpeggiator at its current tempo.
  void setTransport(const mplug::TransportInfo& transport) noexcept
  {
    if (transport.tempo && *transport.tempo > 0.0)
    {
      mTempo = *transport.tempo;
    }
  }

  // Interface for getting generated MIDI events (called by host/adapter)
  struct OutputMidiEvent
  {
    int offset;     // Sample offset within block
    uint8_t status;
    uint8_t data1;
    uint8_t data2;
  };

  const std::vector<OutputMidiEvent>& getGeneratedMidi() const { return mOutputEvents; }
  void clearGeneratedMidi() { mOutputEvents.clear(); }

private:
  enum class Direction { Up, Down, UpDown };

  // Held notes for arpeggiation
  static constexpr std::size_t kMaxHeldNotes = 16;
  std::array<int, kMaxHeldNotes> mHeldNotes{};
  std::size_t mNumHeldNotes = 0;

  // Arpeggio state
  std::size_t mArpIndex = 0;
  int mCurrentOctave = 0;
  bool mGoingUp = true;
  double mPhase = 0.0;
  int mLastNote = -1;  // Last note we triggered (to send note off)
  int mMidiChannel = 0;
  float mLastVelocity = 0.8f;

  double mSampleRate = 44100.0;
  double mTempo = 120.0;  // BPM; follows the host via setTransport(), 120 until the host reports a tempo

  std::vector<OutputMidiEvent> mOutputEvents;

  std::atomic<double> mRate{4.0};       // Notes per beat
  std::atomic<double> mOctaves{2.0};    // Octave range
  std::atomic<double> mDirection{0.0};  // 0=Up, 1=Down, 2=UpDown

  void addHeldNote(int note);
  void removeHeldNote(int note);
  int getNextArpNote();
};
