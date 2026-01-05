#pragma once

#include <mplug/mplug.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string_view>

class MPlugGain
{
public:
  // Static metadata (constexpr)
  static constexpr std::string_view name() { return "MPlug Gain"; }
  static constexpr int inputChannelCount() { return 2; }
  static constexpr int outputChannelCount() { return 2; }
  static constexpr std::size_t parameterCount() { return 1; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 1> sParameters = {{
      {
        .name = "Gain",
        .shortName = "Gain",
        .minValue = -60.0,
        .maxValue = 12.0,
        .defaultValue = 0.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Decibels
      }
    }};
    return sParameters[index];
  }

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing (noexcept for RT safety)
  void process(choc::buffer::ChannelArrayView<const float> inputs,
               choc::buffer::ChannelArrayView<float> outputs) noexcept;

  // Parameter access
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  std::atomic<double> mGainDb{0.0};
  double mSampleRate = 44100.0;
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<MPlugGain>, "MPlugGain must satisfy the Plugin concept");
