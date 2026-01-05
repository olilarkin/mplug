#pragma once

#include <mplug/mplug.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

// SidechainCompressor: Demonstrates multi-bus input (main + sidechain)
// Uses sidechain signal to control compression of main signal
class SidechainCompressor
{
public:
  // Static metadata (constexpr)
  static constexpr std::string_view name() { return "Sidechain Compressor"; }
  static constexpr std::size_t inputBusCount() { return 2; }  // Main + Sidechain
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t index)
  {
    constexpr std::array<mplug::BusInfo, 2> buses = {{
      {"Main", 2, mplug::BusType::Main},
      {"Sidechain", 2, mplug::BusType::SideChain, mplug::BusFlags::Optional}
    }};
    return buses[index];
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }

  static constexpr std::size_t parameterCount() { return 4; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr std::array<mplug::ParameterInfo, 4> sParameters = {{
      {
        .name = "Threshold",
        .shortName = "Thresh",
        .minValue = -60.0,
        .maxValue = 0.0,
        .defaultValue = -20.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Decibels
      },
      {
        .name = "Ratio",
        .shortName = "Ratio",
        .minValue = 1.0,
        .maxValue = 20.0,
        .defaultValue = 4.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Generic
      },
      {
        .name = "Attack",
        .shortName = "Atk",
        .minValue = 0.1,
        .maxValue = 100.0,
        .defaultValue = 10.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Milliseconds
      },
      {
        .name = "Release",
        .shortName = "Rel",
        .minValue = 10.0,
        .maxValue = 1000.0,
        .defaultValue = 100.0,
        .flags = mplug::ParameterFlags::Automatable,
        .unit = mplug::ParameterUnit::Milliseconds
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
  std::atomic<double> mThreshold{-20.0};
  std::atomic<double> mRatio{4.0};
  std::atomic<double> mAttackMs{10.0};
  std::atomic<double> mReleaseMs{100.0};

  double mSampleRate = 44100.0;
  double mEnvelope = 0.0;  // Current envelope follower state
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<SidechainCompressor>, "SidechainCompressor must satisfy the Plugin concept");
static_assert(mplug::totalInputChannels<SidechainCompressor>() == 4, "SidechainCompressor should have 4 input channels (2 main + 2 sidechain)");
static_assert(mplug::totalOutputChannels<SidechainCompressor>() == 2, "SidechainCompressor should have 2 output channels");
