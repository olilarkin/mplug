#pragma once

#include <mplug/mplug.h>
#include <mplug/mplug_synth.h>

#include <atomic>
#include <cmath>

// ============================================================================
// Subtractive Synth Voice
// ============================================================================

/// A subtractive synthesis voice with oscillator, filter, and ADSR envelope
class SubtractiveVoice : public mplug::synth::VoiceBase<>
{
public:
  void trigger(float velocity, bool isRetrigger) override
  {
    mLastVelocity = velocity;
    mEnvelope.trigger(velocity);
    if (!isRetrigger)
    {
      mOscillator.reset();
      mFilter.reset();
    }
    mState = mplug::synth::VoiceState::Active;
  }

  void release() override
  {
    mEnvelope.release();
    mState = mplug::synth::VoiceState::Releasing;
  }

  bool isActive() const override { return mEnvelope.isActive(); }

  void process(mplug::synth::VoiceInputs& inputs, std::span<float> output, int numFrames) noexcept override
  {
    using namespace mplug::synth;

    auto& pitchRamp = getControl(inputs, VoiceControl::Pitch);
    auto& pitchBendRamp = getControl(inputs, VoiceControl::PitchBend);
    auto& pressureRamp = getControl(inputs, VoiceControl::Pressure);
    auto& timbreRamp = getControl(inputs, VoiceControl::Timbre);

    for (int i = 0; i < numFrames; ++i)
    {
      // Get interpolated control values
      float pitch = pitchRamp.valueAt(i) + pitchBendRamp.valueAt(i);
      float pressure = pressureRamp.valueAt(i);
      float timbre = timbreRamp.valueAt(i);

      // Convert MIDI note to frequency
      float frequency = midiNoteToFrequency(pitch);

      // Generate envelope
      float envLevel = mEnvelope.process();

      // Modulate filter cutoff with envelope, pressure, and timbre
      float cutoffMod = envLevel * mEnvToFilter + pressure * 0.3f + timbre * 0.5f;
      float cutoff = mBaseCutoff * (1.0f + cutoffMod);
      cutoff = std::clamp(cutoff, 20.0f, 18000.0f);
      mFilter.setParameters(cutoff, mResonance);

      // Generate and filter audio
      float osc = mOscillator.process(frequency);
      float filtered = mFilter.processLowpass(osc);

      // Apply envelope and accumulate (voices add together)
      output[static_cast<std::size_t>(i)] += filtered * envLevel * 0.3f; // Scale down for headroom
    }

    // Update state if envelope finished
    if (!mEnvelope.isActive())
    {
      mState = mplug::synth::VoiceState::Free;
    }
  }

  void setSampleRate(double sampleRate) override
  {
    VoiceBase<>::setSampleRate(sampleRate);
    mEnvelope.setSampleRate(sampleRate);
    mOscillator.setSampleRate(sampleRate);
    mFilter.setSampleRate(sampleRate);
  }

  // Synthesis parameters (set from plugin parameters)
  void setEnvelopeParameters(const mplug::synth::ADSR::Parameters& params) { mEnvelope.setParameters(params); }
  void setWaveform(mplug::synth::Oscillator::Waveform wf) { mOscillator.setWaveform(wf); }
  void setFilterCutoff(float hz) { mBaseCutoff = hz; }
  void setFilterResonance(float res) { mResonance = res; }
  void setEnvelopeToFilter(float amount) { mEnvToFilter = amount; }

private:
  mplug::synth::ADSR mEnvelope;
  mplug::synth::Oscillator mOscillator;
  mplug::synth::StateVariableFilter mFilter;

  float mBaseCutoff = 2000.0f;
  float mResonance = 0.3f;
  float mEnvToFilter = 0.5f;
};

// ============================================================================
// MPlug Synth Plugin
// ============================================================================

/// A polyphonic subtractive synthesizer demonstrating the mPlug synth engine.
/// Features 8-voice polyphony, ADSR envelope, resonant lowpass filter, and MPE support.
class MPlugSynth
{
public:
  // Plugin metadata
  static constexpr std::string_view name() { return "MPlug Synth"; }
  static constexpr bool processesMidi() { return true; }

  // Split blocks at host parameter changes so automation lands on the exact sample
  static constexpr bool sampleAccurateAutomation() { return true; }

  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 8; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    using namespace mplug;

    switch (index)
    {
      case 0:
        return ParameterInfo{.name = "Attack",
                             .shortName = "Atk",
                             .minValue = 0.001,
                             .maxValue = 2.0,
                             .defaultValue = 0.01,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Seconds};
      case 1:
        return ParameterInfo{.name = "Decay",
                             .shortName = "Dec",
                             .minValue = 0.001,
                             .maxValue = 2.0,
                             .defaultValue = 0.1,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Seconds};
      case 2:
        return ParameterInfo{.name = "Sustain",
                             .shortName = "Sus",
                             .minValue = 0.0,
                             .maxValue = 100.0,
                             .defaultValue = 70.0,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Percent};
      case 3:
        return ParameterInfo{.name = "Release",
                             .shortName = "Rel",
                             .minValue = 0.001,
                             .maxValue = 4.0,
                             .defaultValue = 0.3,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Seconds};
      case 4:
        return ParameterInfo{.name = "Cutoff",
                             .shortName = "Cut",
                             .minValue = 20.0,
                             .maxValue = 18000.0,
                             .defaultValue = 2000.0,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Hertz};
      case 5:
        return ParameterInfo{.name = "Resonance",
                             .shortName = "Res",
                             .minValue = 0.0,
                             .maxValue = 100.0,
                             .defaultValue = 30.0,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Percent};
      case 6:
        return ParameterInfo{.name = "Env to Filter",
                             .shortName = "Env>Flt",
                             .minValue = 0.0,
                             .maxValue = 100.0,
                             .defaultValue = 50.0,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Percent};
      case 7:
        return ParameterInfo{.name = "Master Volume",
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

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing with MIDI
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept;

  // Non-MIDI process for compatibility
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    process(inputs, outputs, mplug::MidiEventsView{});
  }

  // Parameters
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  static constexpr std::size_t kVoiceCount = 8;

  mplug::synth::SynthEngine<SubtractiveVoice, kVoiceCount> mEngine;

  // Parameters (atomic for thread safety)
  std::atomic<double> mAttack{0.01};
  std::atomic<double> mDecay{0.1};
  std::atomic<double> mSustain{70.0};
  std::atomic<double> mRelease{0.3};
  std::atomic<double> mCutoff{2000.0};
  std::atomic<double> mResonance{30.0};
  std::atomic<double> mEnvToFilter{50.0};
  std::atomic<double> mMasterVolume{0.0};

  void updateVoiceParameters();
};

static_assert(mplug::Plugin<MPlugSynth>, "MPlugSynth must satisfy the Plugin concept");
