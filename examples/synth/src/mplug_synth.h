#pragma once

#include <mplug/mplug.h>
#include <choc/audio/choc_SampleBuffers.h>

#include <atomic>
#include <cmath>

/// A simple drone synthesizer demonstrating an instrument plugin.
/// Generates a continuous sine wave tone with controllable frequency and amplitude.
class MPlugSynth
{
public:
  // Plugin metadata
  static constexpr std::string_view name() { return "MPlug Synth"; }
  static constexpr bool processesMidi() { return true; }  // Instruments receive MIDI
  static constexpr std::size_t inputBusCount() { return 0; }  // Instruments have no audio input
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 3; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    using namespace mplug;

    switch (index)
    {
      case 0:
        return ParameterInfo{
          .name = "Frequency",
          .minValue = 20.0,
          .maxValue = 2000.0,
          .defaultValue = 440.0,
          .unit = ParameterUnit::Hertz,
          .flags = ParameterFlags::Automatable
        };
      case 1:
        return ParameterInfo{
          .name = "Amplitude",
          .minValue = 0.0,
          .maxValue = 100.0,
          .defaultValue = 50.0,
          .unit = ParameterUnit::Percent,
          .flags = ParameterFlags::Automatable
        };
      case 2:
        return ParameterInfo{
          .name = "Gate",
          .minValue = 0.0,
          .maxValue = 1.0,
          .defaultValue = 0.0,
          .unit = ParameterUnit::Generic,
          .flags = ParameterFlags::Automatable
        };
      default:
        return ParameterInfo{};
    }
  }

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing
  void process(choc::buffer::ChannelArrayView<const float> inputs,
               choc::buffer::ChannelArrayView<float> outputs) noexcept;

  // Parameters
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  static constexpr double kTwoPi = 6.283185307179586476925286766559;

  double mSampleRate = 44100.0;
  double mPhase = 0.0;

  std::atomic<double> mFrequency{440.0};
  std::atomic<double> mAmplitude{50.0};
  std::atomic<double> mGate{0.0};
};

static_assert(mplug::Plugin<MPlugSynth>, "MPlugSynth must satisfy the Plugin concept");
