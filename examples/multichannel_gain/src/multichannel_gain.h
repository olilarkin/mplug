#pragma once

#include <mplug/mplug.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string_view>

/// MultiChannelGain - A gain plugin that supports any channel count (n×n)
/// Demonstrates flexible channel configuration where input channels must equal output channels
class MultiChannelGain
{
public:
  static constexpr std::string_view name() { return "MultiChannel Gain"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {"Input", 2, mplug::BusType::Main, mplug::BusFlags::FlexibleChannels};
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {"Output", 2, mplug::BusType::Main, mplug::BusFlags::FlexibleChannels};
  }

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

  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  void process(choc::buffer::ChannelArrayView<const float> inputs,
               choc::buffer::ChannelArrayView<float> outputs) noexcept;

  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  std::atomic<double> mGainDb{0.0};
  double mSampleRate = 44100.0;
};

static_assert(mplug::Plugin<MultiChannelGain>, "MultiChannelGain must satisfy the Plugin concept");
static_assert(mplug::hasFlexibleChannels<MultiChannelGain>(), "MultiChannelGain should have flexible channels");
