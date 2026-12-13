#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

// The native editor is implemented for macOS (AppKit) and Windows only
#if defined(_WIN32) || (defined(__APPLE__) && TARGET_OS_OSX)
#define MPLUG_GAIN_HAS_EDITOR 1
#else
#define MPLUG_GAIN_HAS_EDITOR 0
#endif

class MPlugGain
{
public:
  // Static metadata (constexpr)
  static constexpr std::string_view name() { return "MPlug Gain"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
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

  // Split blocks at host parameter changes so automation lands on the exact sample
  static constexpr bool sampleAccurateAutomation() { return true; }

  // Editor support
  static constexpr bool hasEditor() { return MPLUG_GAIN_HAS_EDITOR != 0; }
  static constexpr mplug::EditorSize defaultEditorSize() { return {400, 300}; }

  void* createEditor(void* parentView, mplug::WindowType windowType);
  void destroyEditor();

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing (noexcept for RT safety)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  // Parameter access
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

private:
  std::atomic<double> mGainDb{0.0};
  double mSampleRate = 44100.0;
  void* mEditorView = nullptr;
};

// Verify concept satisfaction at compile time
static_assert(mplug::Plugin<MPlugGain>, "MPlugGain must satisfy the Plugin concept");
static_assert(mplug::totalInputChannels<MPlugGain>() == 2, "MPlugGain should have 2 input channels");
static_assert(mplug::totalOutputChannels<MPlugGain>() == 2, "MPlugGain should have 2 output channels");
