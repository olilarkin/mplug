#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <string_view>

// Forward declaration
namespace rosic
{
class Open303;
}

namespace chat303_v2
{
// Waveform names for stepped parameter
inline constexpr std::string_view kWaveformNames[] = {"Saw", "Square"};
inline constexpr std::size_t kWaveformCount = 2;

// Enable/disable names for stepped parameters
inline constexpr std::string_view kEnableNames[] = {"Off", "On"};
inline constexpr std::size_t kEnableCount = 2;
} // namespace chat303_v2

/// Chat303 V2 - TB-303 Style Acid Bass Synthesizer with Open303 Engine
///
/// A monophonic bass synthesizer featuring:
/// - Authentic Open303 synthesis engine
/// - Extended Devil Fish style parameters
/// - Tanh distortion with tone control
/// - Stereo delay effect
class Chat303V2
{
public:
  static constexpr std::string_view name() { return "Chat303 V2"; }
  static constexpr bool processesMidi() { return true; }

  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

  // Parameter indices
  enum Param
  {
    // Core 303 (8)
    pWaveform = 0, // 0 = Saw, 1 = Square
    pTuning,       // Master tuning (420-460 Hz)
    pCutoff,       // Filter cutoff (200-10000 Hz)
    pResonance,    // Filter resonance (0-100%)
    pEnvMod,       // Envelope to filter amount (0-100%)
    pDecay,        // Envelope decay time (30-3000 ms)
    pAccent,       // Accent intensity (0-100%)
    pVolume,       // Master volume (-60 to +12 dB)

    // Extended 303 - Devil Fish style (4)
    pSlideTime,    // Slide time (10-200 ms)
    pAccentDecay,  // Accent decay time (30-3000 ms)
    pFeedbackHPF,  // Feedback highpass (20-500 Hz)
    pSoftAttack,   // Normal attack time (0.3-30 ms)

    // Distortion (4)
    pDistEnable, // Enable distortion (0/1)
    pDistDrive,  // Drive amount (0-24 dB)
    pDistMix,    // Wet/dry mix (0-100%)
    pDistTone,   // Tone/lowpass (200-8000 Hz)

    // Delay (4)
    pDelayEnable,   // Enable delay (0/1)
    pDelayTime,     // Delay time (10-1000 ms)
    pDelayFeedback, // Feedback (0-90%)
    pDelayMix,      // Wet/dry mix (0-100%)

    // Sequencer (20)
    pTempo,        // BPM (60-240)
    pOctave,       // Base octave shift (-2 to +2)
    pPlaying,      // Playing state (0/1)
    pStepPosition, // Current step (0-15, read-only output)
    pStep0,        // Step 0: packed value (note + accent*256 + slide*512)
    pStep1,
    pStep2,
    pStep3,
    pStep4,
    pStep5,
    pStep6,
    pStep7,
    pStep8,
    pStep9,
    pStep10,
    pStep11,
    pStep12,
    pStep13,
    pStep14,
    pStep15,

    pCount
  };

  static constexpr std::size_t parameterCount() { return pCount; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    using namespace mplug;

    switch (index)
    {
      // Core 303 parameters
      case pWaveform:
        return ParameterInfo{
          .name = "Waveform",
          .shortName = "Wave",
          .minValue = 0.0,
          .maxValue = static_cast<double>(chat303_v2::kWaveformCount - 1),
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic,
          .valueStrings = chat303_v2::kWaveformNames,
          .valueStringCount = chat303_v2::kWaveformCount};
      case pTuning:
        return ParameterInfo{
          .name = "Tuning",
          .shortName = "Tune",
          .minValue = 420.0,
          .maxValue = 460.0,
          .defaultValue = 440.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Hertz};
      case pCutoff:
        return ParameterInfo{
          .name = "Cutoff",
          .shortName = "Cut",
          .minValue = 200.0,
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
          .minValue = 30.0,
          .maxValue = 3000.0,
          .defaultValue = 200.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Milliseconds};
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

      // Extended 303 parameters (Devil Fish style)
      case pSlideTime:
        return ParameterInfo{
          .name = "Slide Time",
          .shortName = "Slide",
          .minValue = 10.0,
          .maxValue = 200.0,
          .defaultValue = 60.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Milliseconds};
      case pAccentDecay:
        return ParameterInfo{
          .name = "Accent Decay",
          .shortName = "AccDec",
          .minValue = 30.0,
          .maxValue = 3000.0,
          .defaultValue = 200.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Milliseconds};
      case pFeedbackHPF:
        return ParameterInfo{
          .name = "Feedback HPF",
          .shortName = "FbHPF",
          .minValue = 20.0,
          .maxValue = 500.0,
          .defaultValue = 150.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Hertz};
      case pSoftAttack:
        return ParameterInfo{
          .name = "Soft Attack",
          .shortName = "SoftAtk",
          .minValue = 0.3,
          .maxValue = 30.0,
          .defaultValue = 3.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Milliseconds};

      // Distortion parameters
      case pDistEnable:
        return ParameterInfo{
          .name = "Dist Enable",
          .shortName = "DistOn",
          .minValue = 0.0,
          .maxValue = static_cast<double>(chat303_v2::kEnableCount - 1),
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic,
          .valueStrings = chat303_v2::kEnableNames,
          .valueStringCount = chat303_v2::kEnableCount};
      case pDistDrive:
        return ParameterInfo{
          .name = "Dist Drive",
          .shortName = "Drive",
          .minValue = 0.0,
          .maxValue = 24.0,
          .defaultValue = 6.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Decibels};
      case pDistMix:
        return ParameterInfo{
          .name = "Dist Mix",
          .shortName = "DistMix",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 100.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};
      case pDistTone:
        return ParameterInfo{
          .name = "Dist Tone",
          .shortName = "Tone",
          .minValue = 200.0,
          .maxValue = 8000.0,
          .defaultValue = 4000.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Hertz};

      // Delay parameters
      case pDelayEnable:
        return ParameterInfo{
          .name = "Delay Enable",
          .shortName = "DlyOn",
          .minValue = 0.0,
          .maxValue = static_cast<double>(chat303_v2::kEnableCount - 1),
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic,
          .valueStrings = chat303_v2::kEnableNames,
          .valueStringCount = chat303_v2::kEnableCount};
      case pDelayTime:
        return ParameterInfo{
          .name = "Delay Time",
          .shortName = "DlyTime",
          .minValue = 10.0,
          .maxValue = 1000.0,
          .defaultValue = 250.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Milliseconds};
      case pDelayFeedback:
        return ParameterInfo{
          .name = "Delay Feedback",
          .shortName = "DlyFb",
          .minValue = 0.0,
          .maxValue = 90.0,
          .defaultValue = 30.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};
      case pDelayMix:
        return ParameterInfo{
          .name = "Delay Mix",
          .shortName = "DlyMix",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 30.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Percent};

      // Sequencer parameters
      case pTempo:
        return ParameterInfo{
          .name = "Tempo",
          .shortName = "BPM",
          .minValue = 60.0,
          .maxValue = 240.0,
          .defaultValue = 120.0,
          .flags = ParameterFlags::Automatable,
          .unit = ParameterUnit::Generic};
      case pOctave:
        return ParameterInfo{
          .name = "Octave",
          .shortName = "Oct",
          .minValue = -2.0,
          .maxValue = 2.0,
          .defaultValue = -2.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic};
      case pPlaying:
        return ParameterInfo{
          .name = "Playing",
          .shortName = "Play",
          .minValue = 0.0,
          .maxValue = static_cast<double>(chat303_v2::kEnableCount - 1),
          .defaultValue = 0.0,
          .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
          .unit = ParameterUnit::Generic,
          .valueStrings = chat303_v2::kEnableNames,
          .valueStringCount = chat303_v2::kEnableCount};
      case pStepPosition:
        return ParameterInfo{
          .name = "Step",
          .shortName = "Step",
          .minValue = 0.0,
          .maxValue = 15.0,
          .defaultValue = 0.0,
          .flags = ParameterFlags::ReadOnly | ParameterFlags::Hidden,
          .unit = ParameterUnit::Generic};
      case pStep0:
      case pStep1:
      case pStep2:
      case pStep3:
      case pStep4:
      case pStep5:
      case pStep6:
      case pStep7:
      case pStep8:
      case pStep9:
      case pStep10:
      case pStep11:
      case pStep12:
      case pStep13:
      case pStep14:
      case pStep15:
      {
        const auto stepNum = index - pStep0;
        // Steps are hidden from normal UI - controlled by sequencer grid
        // Value encoding: bits 0-7 = note (0=rest, 1-128=MIDI), bit 8 = accent, bit 9 = slide
        return ParameterInfo{
          .name = "Step",
          .shortName = "Stp",
          .minValue = 0.0,
          .maxValue = 896.0, // 128 + 256 + 512
          .defaultValue = stepNum == 0 ? 37.0 : 0.0, // First step = C2 (MIDI 36 + 1), rest = off
          .flags = ParameterFlags::Automatable | ParameterFlags::Hidden,
          .unit = ParameterUnit::Generic};
      }

      default:
        return ParameterInfo{};
    }
  }

  Chat303V2();
  ~Chat303V2();

  // Non-copyable, non-movable (due to unique_ptr to incomplete type)
  Chat303V2(const Chat303V2&) = delete;
  Chat303V2& operator=(const Chat303V2&) = delete;
  Chat303V2(Chat303V2&&) = delete;
  Chat303V2& operator=(Chat303V2&&) = delete;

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
  // Open303 synth engine
  std::unique_ptr<rosic::Open303> mSynth;

  // Sample rate
  double mSampleRate = 44100.0;

  // Parameters
  std::array<std::atomic<double>, pCount> mParams;

  // Distortion state
  float mDistLowpassState = 0.0f;
  float mDistLowpassCoef = 0.5f;

  // Delay state
  std::vector<float> mDelayBufferL;
  std::vector<float> mDelayBufferR;
  int mDelayWritePos = 0;
  int mDelaySamples = 0;

  // Current note for note-off handling
  int mCurrentNote = -1;

  // Sequencer state tracking
  bool mWasPlaying = false;
  int mLastStep = -1;
  double mStepPhase = 0.0; // Accumulated phase for step tracking (0.0 - 16.0)

  // Helper to get parameter
  double getParam(Param p) const { return mParams[p].load(std::memory_order_relaxed); }

  // Apply synth parameters to Open303
  void updateSynthParameters();

  // Update sequencer pattern from parameters
  void updateSequencerPattern();

  // Process distortion
  float processDistortion(float input) noexcept;

  // Process delay (stereo)
  void processDelay(float& left, float& right) noexcept;
};

static_assert(mplug::Plugin<Chat303V2>, "Chat303V2 must satisfy the Plugin concept");
