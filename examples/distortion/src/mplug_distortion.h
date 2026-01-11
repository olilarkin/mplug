#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string_view>

// Distortion algorithm identifiers
namespace distortion
{
enum class Algorithm : int
{
  HardClip = 0,   // Simple hard clipping
  SoftClip = 1,   // Tanh-based soft saturation
  Tube = 2,       // Asymmetric tube-style warmth
  Foldback = 3,   // Signal folds back at threshold
  Bitcrusher = 4  // Bit depth reduction
};

constexpr int kAlgorithmCount = 5;

// Value strings for the algorithm parameter
constexpr std::string_view kAlgorithmNames[] = {"Hard Clip", "Soft Clip", "Tube", "Foldback", "Bitcrusher"};
}  // namespace distortion

class MPlugDistortion
{
public:
  // Static metadata (constexpr)
  static constexpr std::string_view name() { return "MPlug Distortion"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 4; }

  // Parameter indices for clarity
  enum ParamIndex : std::size_t
  {
    Drive = 0,
    Algorithm = 1,
    Mix = 2,
    Output = 3
  };

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 4> sParameters = {{
      {.name = "Drive",
       .shortName = "Drive",
       .minValue = 0.0,
       .maxValue = 40.0,
       .defaultValue = 12.0,
       .flags = mplug::ParameterFlags::Automatable,
       .unit = mplug::ParameterUnit::Decibels},
      {.name = "Algorithm",
       .shortName = "Algo",
       .minValue = 0.0,
       .maxValue = static_cast<double>(distortion::kAlgorithmCount - 1),
       .defaultValue = 0.0,
       .flags = mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped,
       .unit = mplug::ParameterUnit::Generic,
       .valueStrings = distortion::kAlgorithmNames,
       .valueStringCount = distortion::kAlgorithmCount},
      {.name = "Mix",
       .shortName = "Mix",
       .minValue = 0.0,
       .maxValue = 100.0,
       .defaultValue = 100.0,
       .flags = mplug::ParameterFlags::Automatable,
       .unit = mplug::ParameterUnit::Percent},
      {.name = "Output",
       .shortName = "Out",
       .minValue = -24.0,
       .maxValue = 12.0,
       .defaultValue = 0.0,
       .flags = mplug::ParameterFlags::Automatable,
       .unit = mplug::ParameterUnit::Decibels},
    }};
    return sParameters[index];
  }

  // No editor for this example
  static constexpr bool hasEditor() { return false; }

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing (noexcept for RT safety)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  // Parameter access
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  // Distortion algorithms (inline for RT performance)
  static float hardClip(float sample, float drive) noexcept
  {
    const float driven = sample * drive;
    return std::clamp(driven, -1.0f, 1.0f);
  }

  static float softClip(float sample, float drive) noexcept
  {
    const float driven = sample * drive;
    return std::tanh(driven);
  }

  static float tubeDistortion(float sample, float drive) noexcept
  {
    // Asymmetric tube-style saturation
    // Positive half gets more saturation than negative
    const float driven = sample * drive;
    if (driven >= 0.0f)
    {
      // Soft saturation for positive
      return 1.0f - std::exp(-driven);
    }
    else
    {
      // Slightly harder saturation for negative (asymmetry)
      return -1.0f + std::exp(driven * 0.8f);
    }
  }

  static float foldback(float sample, float drive) noexcept
  {
    // Foldback distortion - signal wraps when exceeding threshold
    float driven = sample * drive;
    const float threshold = 1.0f;

    // Fold the signal back when it exceeds the threshold
    while (std::abs(driven) > threshold)
    {
      if (driven > threshold)
      {
        driven = 2.0f * threshold - driven;
      }
      else if (driven < -threshold)
      {
        driven = -2.0f * threshold - driven;
      }
    }
    return driven;
  }

  static float bitcrush(float sample, float drive) noexcept
  {
    // Bit depth reduction based on drive
    // Drive 0 = 16 bits, Drive 40 = ~2 bits
    const float bits = 16.0f - (drive / 40.0f) * 14.0f;  // 16 to 2 bits
    const float levels = std::pow(2.0f, bits);
    return std::round(sample * levels) / levels;
  }

  // Parameters (atomic for thread-safe access)
  std::atomic<double> mDrive{12.0};
  std::atomic<int> mAlgorithm{0};
  std::atomic<double> mMix{100.0};
  std::atomic<double> mOutput{0.0};

  double mSampleRate = 44100.0;
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<MPlugDistortion>, "MPlugDistortion must satisfy the Plugin concept");
static_assert(mplug::totalInputChannels<MPlugDistortion>() == 2, "MPlugDistortion should have 2 input channels");
static_assert(mplug::totalOutputChannels<MPlugDistortion>() == 2, "MPlugDistortion should have 2 output channels");
