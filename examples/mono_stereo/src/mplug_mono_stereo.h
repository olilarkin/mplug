#pragma once

#include <mplug/mplug.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

// MonoToStereo: Demonstrates N-M channel configuration (1 input -> 2 outputs)
class MonoToStereo
{
public:
  // Static metadata (constexpr)
  static constexpr std::string_view name() { return "Mono To Stereo"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 1}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 1; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 1> sParameters = {{
      {
        .name = "Pan",
        .shortName = "Pan",
        .minValue = -1.0,
        .maxValue = 1.0,
        .defaultValue = 0.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Generic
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
  std::atomic<double> mPan{0.0};
  double mSampleRate = 44100.0;
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<MonoToStereo>, "MonoToStereo must satisfy the Plugin concept");
static_assert(mplug::totalInputChannels<MonoToStereo>() == 1, "MonoToStereo should have 1 input channel");
static_assert(mplug::totalOutputChannels<MonoToStereo>() == 2, "MonoToStereo should have 2 output channels");
