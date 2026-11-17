#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>
#include <vector>

/// MPlugSurroundReverb - A simple 5.1 surround reverb effect
/// Demonstrates 6-channel I/O configuration
class MPlugSurroundReverb
{
public:
  static constexpr std::string_view name() { return "MPlugSurroundReverb"; }

  // 5.1 surround: L, R, C, LFE, Ls, Rs (6 channels)
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {"5.1 In", 6};
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {"5.1 Out", 6};
  }

  static constexpr std::size_t parameterCount() { return 3; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 3> params = {{
      {"Mix", "Mix", 0.0, 100.0, 30.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Percent},
      {"Decay", "Decay", 0.1, 10.0, 2.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Seconds},
      {"PreDelay", "PreDly", 0.0, 200.0, 20.0, mplug::ParameterFlags::Automatable, mplug::ParameterUnit::Milliseconds}
    }};
    return params[index];
  }

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  // The reverb keeps ringing after the input stops for its pre-delay plus the
  // time its slowest comb filter takes to decay by 60 dB. One feedback gain is
  // shared by every comb, so the longest comb outlasts the Decay setting.
  double tailSeconds() const noexcept
  {
    const double slowestCombDecay = mDecay.load(std::memory_order_relaxed) * kLongestCombDelayMs / kFeedbackReferenceDelayMs;
    return mPreDelayMs.load(std::memory_order_relaxed) / 1000.0 + slowestCombDecay;
  }

private:
  static constexpr std::size_t kNumChannels = 6;

  // The feedback gain is computed for a comb of this length, which therefore
  // decays by 60 dB in exactly the Decay time; other combs scale with their length
  static constexpr double kFeedbackReferenceDelayMs = 40.0;

  // Longest comb delay in the table in prepare()
  static constexpr double kLongestCombDelayMs = 49.7;
  static constexpr std::size_t kMaxDelayLength = 192000; // 1 second at 192kHz

  // Simple delay lines for each channel (comb filter style reverb)
  struct DelayLine
  {
    std::vector<float> buffer;
    std::size_t writePos = 0;
    std::size_t delaySamples = 0;
  };

  // Per-channel delay lines (4 per channel for simple reverb)
  static constexpr std::size_t kDelaysPerChannel = 4;
  std::array<std::array<DelayLine, kDelaysPerChannel>, kNumChannels> mDelayLines;

  double mSampleRate = 44100.0;

  std::atomic<double> mMix{30.0};
  std::atomic<double> mDecay{2.0};
  std::atomic<double> mPreDelayMs{20.0};
};
