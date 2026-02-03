#pragma once

#include <mplug/mplug.h>
#include <mplug/mplug_synth_dsp.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace chat303
{
// Waveform names for stepped parameter
inline constexpr std::string_view kWaveformNames[] = {"Saw", "Square"};
inline constexpr std::size_t kWaveformCount = 2;
} // namespace chat303

/// Chat303 - TB-303 Style Acid Bass Synthesizer
///
/// A monophonic bass synthesizer with:
/// - Saw/Square oscillator (PolyBLEP anti-aliased)
/// - Resonant lowpass filter
/// - Decay-only envelope (no sustain)
/// - Accent modulation of filter and volume
/// - Slide (portamento) between notes
/// - 16-step pattern sequencer (handled externally)
class Chat303
{
public:
  static constexpr std::string_view name() { return "Chat303"; }
  static constexpr bool processesMidi() { return true; }

  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

  // Parameter indices
  enum Param
  {
    pWaveform = 0, // 0 = Saw, 1 = Square
    pCutoff,       // Filter cutoff (100-10000 Hz)
    pResonance,    // Filter resonance (0-100%)
    pEnvMod,       // Envelope to filter amount (0-100%)
    pDecay,        // Envelope decay time (50-2000 ms)
    pAccent,       // Accent intensity (0-100%)
    pVolume,       // Master volume (-60 to +12 dB)
    pCount
  };

  static constexpr std::size_t parameterCount() { return pCount; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    using namespace mplug;

    switch (index)
    {
      case pWaveform:
        return ParameterInfo{
          .name = "Waveform",
          .shortName = "Wave",
          .minValue = 0.0,
          .maxValue = static_cast<double>(chat303::kWaveformCount - 1),
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic,
          .valueStrings = chat303::kWaveformNames,
          .valueStringCount = chat303::kWaveformCount};
      case pCutoff:
        return ParameterInfo{
          .name = "Cutoff",
          .shortName = "Cut",
          .minValue = 100.0,
          .maxValue = 10000.0,
          .defaultValue = 500.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Hertz};
      case pResonance:
        return ParameterInfo{
          .name = "Resonance",
          .shortName = "Reso",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 60.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};
      case pEnvMod:
        return ParameterInfo{
          .name = "Env Mod",
          .shortName = "EnvMod",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 80.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};
      case pDecay:
        return ParameterInfo{
          .name = "Decay",
          .shortName = "Dec",
          .minValue = 0.05,
          .maxValue = 2.0,
          .defaultValue = 0.2,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Seconds};
      case pAccent:
        return ParameterInfo{
          .name = "Accent",
          .shortName = "Acc",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 50.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};
      case pVolume:
        return ParameterInfo{
          .name = "Volume",
          .shortName = "Vol",
          .minValue = -60.0,
          .maxValue = 12.0,
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Decibels};
      default:
        return ParameterInfo{};
    }
  }

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept;

  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    process(inputs, outputs, mplug::MidiEventsView{});
  }

private:
  // Voice state
  bool mGateOpen = false;
  float mVelocity = 0.0f;
  bool mAccentActive = false;
  bool mSlideActive = false;

  // Current and target pitch for slide
  float mCurrentPitch = 36.0f; // MIDI note
  float mTargetPitch = 36.0f;
  float mSlideRate = 0.0f;

  // Oscillator
  mplug::synth::Oscillator mOscillator;
  mplug::synth::Oscillator::Waveform mCurrentWaveform = mplug::synth::Oscillator::Waveform::Saw;

  // Filter
  mplug::synth::StateVariableFilter mFilter;

  // Envelope (decay-only for 303 style)
  float mEnvelope = 0.0f;
  float mEnvDecayCoef = 0.999f;

  // Filter envelope (separate for accent modulation)
  float mFilterEnvelope = 0.0f;
  float mFilterEnvDecayCoef = 0.999f;

  double mSampleRate = 44100.0;

  // Parameters
  std::array<std::atomic<double>, pCount> mParams;

  // Helper to get parameter
  double getParam(Param p) const { return mParams[p].load(std::memory_order_relaxed); }

  // Calculate decay coefficient
  float calcDecayCoef(double decayTime) const;

  // MIDI handling
  void handleNoteOn(int note, float velocity);
  void handleNoteOff(int note);
};

static_assert(mplug::Plugin<Chat303>, "Chat303 must satisfy the Plugin concept");
