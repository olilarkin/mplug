#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>

/// MPlugDrumMachine - A simple drum synthesizer with multi-output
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

  static constexpr std::size_t parameterCount() { return 2; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 2> params = {{
      {"Volume", "Vol", -60.0, 6.0, 0.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Decibels},
      {"Decay", "Decay", 0.01, 1.0, 0.3, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds}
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
  // Simple synthesized drum voice
  struct DrumVoice
  {
    bool active = false;
    float velocity = 0.0f;
    float phase = 0.0f;
    float envelope = 0.0f;
    float frequency = 100.0f;
    float freqDecay = 0.5f;    // Pitch envelope
    int busIndex = 0;          // Which output bus (0 = Main/Kick, 1 = Kick, 2 = Snare, etc.)
    int drumType = 0;          // 0 = Kick, 1 = Snare, 2 = HiHat, 3 = Tom
  };

  static constexpr std::size_t kMaxVoices = 8;
  std::array<DrumVoice, kMaxVoices> mVoices;

  double mSampleRate = 44100.0;
  std::atomic<double> mVolumeDb{0.0};
  std::atomic<double> mDecay{0.3};

  // Noise generator state for snare/hihat
  uint32_t mNoiseState = 12345;
  float nextNoise();

  // MIDI note handling
  void handleNoteOn(int note, float velocity);
};
