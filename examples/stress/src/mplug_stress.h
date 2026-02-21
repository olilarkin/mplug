#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>
#include <vector>

namespace stress
{
enum class Algorithm : int
{
  BiquadCascade = 0,
  FirFilter = 1,
  Waveshaper = 2,
  OscillatorBank = 3
};

constexpr int kAlgorithmCount = 4;
constexpr int kMaxStages = 256;

constexpr std::string_view kAlgorithmNames[] = {"Biquad Cascade", "FIR Filter", "Waveshaper", "Oscillator Bank"};
}  // namespace stress

class MPlugStress
{
public:
  static constexpr std::string_view name() { return "MPlug Stress"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 3; }

  enum ParamIndex : std::size_t
  {
    Algorithm = 0,
    Stages = 1,
    Mix = 2
  };

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 3> sParameters = {{
      {.name = "Algorithm",
       .shortName = "Algo",
       .minValue = 0.0,
       .maxValue = static_cast<double>(stress::kAlgorithmCount - 1),
       .defaultValue = 0.0,
       .flags = mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped,
       .unit = mplug::ParameterUnit::Generic,
       .valueStrings = stress::kAlgorithmNames,
       .valueStringCount = stress::kAlgorithmCount},
      {.name = "Stages",
       .shortName = "Stgs",
       .minValue = 1.0,
       .maxValue = static_cast<double>(stress::kMaxStages),
       .defaultValue = 16.0,
       .flags = mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped,
       .unit = mplug::ParameterUnit::Generic},
      {.name = "Mix",
       .shortName = "Mix",
       .minValue = 0.0,
       .maxValue = 100.0,
       .defaultValue = 100.0,
       .flags = mplug::ParameterFlags::Automatable,
       .unit = mplug::ParameterUnit::Percent},
    }};
    return sParameters[index];
  }

  static constexpr bool hasEditor() { return false; }

  void prepare(double sampleRate, int maxBlockSize);
  void reset();
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  // Biquad state
  struct BiquadState
  {
    float z1 = 0;
    float z2 = 0;
  };
  struct BiquadCoeffs
  {
    float b0 = 0;
    float b1 = 0;
    float b2 = 0;
    float a1 = 0;
    float a2 = 0;
  };
  std::array<std::vector<BiquadState>, 2> mBiquadStates;
  BiquadCoeffs mBiquadCoeffs;

  // FIR state (power-of-2 circular buffer)
  static constexpr int kFirTapsPerStage = 16;
  std::array<std::vector<float>, 2> mFirDelayLine;
  std::vector<float> mFirCoeffs;
  std::array<int, 2> mFirWritePos{};
  int mFirDelayLineSize = 0;
  int mFirDelayLineMask = 0;

  // Oscillator state
  std::array<std::vector<float>, 2> mOscPhases;

  // Parameters
  std::atomic<double> mAlgorithm{0.0};
  std::atomic<double> mStages{16.0};
  std::atomic<double> mMix{100.0};

  double mSampleRate = 44100.0;
};

static_assert(mplug::Plugin<MPlugStress>, "MPlugStress must satisfy the Plugin concept");
static_assert(mplug::totalInputChannels<MPlugStress>() == 2, "MPlugStress should have 2 input channels");
static_assert(mplug::totalOutputChannels<MPlugStress>() == 2, "MPlugStress should have 2 output channels");
