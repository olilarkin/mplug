#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>

/// MPlugDrumMachine - A drum synthesizer with per-drum timbre controls
/// Demonstrates multi-bus output configuration (main + aux outputs)
class MPlugDrumMachine
{
public:
  static constexpr std::string_view name() { return "MPlugDrumMachine"; }
  static constexpr bool processesMidi() { return true; }  // Instruments receive MIDI

  // No audio input (instrument)
  static constexpr std::size_t inputBusCount() { return 0; }

  // 5 stereo output buses: Main, Kick, Snare, HiHat, Toms
  static constexpr std::size_t outputBusCount() { return 5; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {};
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t index)
  {
    constexpr std::array<mplug::BusInfo, 5> buses = {{
      {"Main", 2, mplug::BusType::Main},
      {"Kick", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
      {"Snare", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
      {"HiHat", 2, mplug::BusType::Aux, mplug::BusFlags::Optional},
      {"Toms", 2, mplug::BusType::Aux, mplug::BusFlags::Optional}
    }};
    return buses[index];
  }

  // Parameter indices
  enum Param
  {
    // Master
    pVolume = 0,

    // Kick parameters
    pKickPitch,      // Base frequency (30-100 Hz)
    pKickPitchDecay, // Pitch envelope decay time (0.01-0.5 s)
    pKickClick,      // Transient click amount (0-100%)
    pKickDecay,      // Amplitude decay time (0.05-2.0 s)

    // Snare parameters
    pSnarePitch,  // Body frequency (80-400 Hz)
    pSnareNoise,  // Noise vs tone balance (0-100%)
    pSnareSnap,   // Snappy noise burst amount (0-100%)
    pSnareDecay,  // Amplitude decay time (0.05-2.0 s)

    // HiHat parameters
    pHiHatColor,       // Filter frequency - brightness (1000-15000 Hz)
    pHiHatTone,        // Pitched component amount (0-100%)
    pHiHatOpenDecay,   // Open hihat decay (0.1-2.0 s)
    pHiHatClosedDecay, // Closed hihat decay (0.01-0.3 s)

    // Tom parameters
    pTomPitch,      // Base pitch offset in semitones (-12 to +12)
    pTomPitchDecay, // Pitch envelope decay (0.01-0.5 s)
    pTomDecay,      // Amplitude decay time (0.05-2.0 s)

    pCount
  };

  static constexpr std::size_t parameterCount() { return pCount; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, pCount> params = {{
      // Master
      {"Volume", "Vol", -60.0, 6.0, 0.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Decibels},

      // Kick
      {"Kick Pitch", "K Pitch", 30.0, 100.0, 60.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Hertz},
      {"Kick Pitch Decay", "K PDecay", 0.01, 0.5, 0.15, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},
      {"Kick Click", "K Click", 0.0, 100.0, 30.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Percent},
      {"Kick Decay", "K Decay", 0.05, 2.0, 0.4, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},

      // Snare
      {"Snare Pitch", "S Pitch", 80.0, 400.0, 180.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Hertz},
      {"Snare Noise", "S Noise", 0.0, 100.0, 50.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Percent},
      {"Snare Snap", "S Snap", 0.0, 100.0, 60.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Percent},
      {"Snare Decay", "S Decay", 0.05, 2.0, 0.25, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},

      // HiHat
      {"HiHat Color", "HH Color", 1000.0, 15000.0, 8000.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Hertz},
      {"HiHat Tone", "HH Tone", 0.0, 100.0, 10.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Percent},
      {"HiHat Open Decay", "HH Open", 0.1, 2.0, 0.5, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},
      {"HiHat Closed Decay", "HH Closed", 0.01, 0.3, 0.05, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},

      // Toms
      {"Tom Pitch", "T Pitch", -12.0, 12.0, 0.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Semitones},
      {"Tom Pitch Decay", "T PDecay", 0.01, 0.5, 0.1, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},
      {"Tom Decay", "T Decay", 0.05, 2.0, 0.35, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},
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

private:
  // Drum types
  enum DrumType
  {
    Kick = 0,
    Snare = 1,
    HiHat = 2,
    Tom = 3
  };

  // Synthesized drum voice with multiple envelopes
  struct DrumVoice
  {
    bool active = false;
    float velocity = 0.0f;
    float phase = 0.0f;
    float envelope = 0.0f;      // Main amplitude envelope
    float clickEnvelope = 0.0f; // Short transient envelope for click/snap
    float frequency = 100.0f;   // Current oscillator frequency
    float baseFrequency = 100.0f; // Base frequency before pitch envelope
    float decayCoef = 0.999f;   // Amplitude decay coefficient
    float clickDecayCoef = 0.99f; // Click envelope decay coefficient
    float pitchDecayCoef = 0.99f; // Pitch envelope decay coefficient
    float pitchEnvelope = 1.0f;   // Pitch envelope (1.0 = full, decays to 0)

    // HiHat filter state
    float filterState = 0.0f;
    float filterCoef = 0.5f;    // Highpass filter coefficient

    int busIndex = 0;           // Which output bus (0 = Main, 1 = Kick, 2 = Snare, etc.)
    DrumType drumType = Kick;

    // Drum-specific parameters (cached from atomics at note-on)
    float noiseAmount = 0.0f;   // Snare: noise vs tone mix
    float clickAmount = 0.0f;   // Kick: click, Snare: snap
    float toneAmount = 0.0f;    // HiHat: pitched component
    int midiNote = 0;           // Original MIDI note (for tom pitch variation)
  };

  static constexpr std::size_t kMaxVoices = 8;
  std::array<DrumVoice, kMaxVoices> mVoices;

  double mSampleRate = 44100.0;

  // Parameter storage
  std::array<std::atomic<double>, pCount> mParams;

  // Noise generator state for snare/hihat
  uint32_t mNoiseState = 12345;
  float nextNoise();

  // Bandlimited noise (filtered)
  float nextFilteredNoise(DrumVoice& voice);

  // Helper to get parameter with default
  double getParam(Param p) const { return mParams[p].load(std::memory_order_relaxed); }

  // Calculate decay coefficient from time in seconds
  float calcDecayCoef(double decayTime) const;

  // MIDI note handling
  void handleNoteOn(int note, float velocity);
};
