// MPlug Faust Architecture File
//
// This file is used by the Faust compiler to generate mPlug-compatible C++ code.
// Usage: faust -a mplug_faust_arch.cpp -cn PluginName -o output.cpp input.dsp

#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <vector>

// Faust intrinsics
<<includeIntrinsic>>

// Faust class definition placeholder
<<includeclass>>

// Helper to count parameters at compile time
template<typename DSP>
class ParameterCounter : public UI
{
public:
  void openTabBox(const char*) override {}
  void openHorizontalBox(const char*) override {}
  void openVerticalBox(const char*) override {}
  void closeBox() override {}

  void addButton(const char*, FAUSTFLOAT*) override { ++count; }
  void addCheckButton(const char*, FAUSTFLOAT*) override { ++count; }
  void addVerticalSlider(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { ++count; }
  void addHorizontalSlider(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { ++count; }
  void addNumEntry(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override { ++count; }
  void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addSoundfile(const char*, const char*, Soundfile**) override {}

  std::size_t count = 0;
};

// Parameter info collector
struct FaustParamInfo
{
  const char* name = "";
  double init = 0.0;
  double min = 0.0;
  double max = 1.0;
  double step = 0.01;
  FAUSTFLOAT* zone = nullptr;
  bool isButton = false;
};

template<std::size_t MaxParams>
class ParameterCollector : public UI
{
public:
  void openTabBox(const char*) override {}
  void openHorizontalBox(const char*) override {}
  void openVerticalBox(const char*) override {}
  void closeBox() override {}

  void addButton(const char* label, FAUSTFLOAT* zone) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, 0.0, 0.0, 1.0, 1.0, zone, true};
      ++count;
    }
  }

  void addCheckButton(const char* label, FAUSTFLOAT* zone) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, 0.0, 0.0, 1.0, 1.0, zone, true};
      ++count;
    }
  }

  void addVerticalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addHorizontalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addNumEntry(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addSoundfile(const char*, const char*, Soundfile**) override {}

  std::array<FaustParamInfo, MaxParams> params;
  std::size_t count = 0;
};

// Extract short name from Faust label (remove group prefixes)
inline const char* extractShortName(const char* label)
{
  const char* result = label;
  for (const char* p = label; *p; ++p)
  {
    if (*p == '/')
    {
      result = p + 1;
    }
  }
  return result;
}

// MPlug plugin class wrapping Faust DSP
class FAUST_CLASS_NAME
{
public:
  // Determine parameter count at runtime (would be better at compile time)
  static constexpr std::size_t kMaxParameters = 64;

  FAUST_CLASS_NAME()
  {
    mDSP.buildUserInterface(&mParamCollector);
    mParamCount = mParamCollector.count;

    // Initialize parameter values from Faust defaults
    for (std::size_t i = 0; i < mParamCount; ++i)
    {
      mParameterValues[i].store(mParamCollector.params[i].init, std::memory_order_relaxed);
    }
  }

  // Static metadata
  static constexpr std::string_view name()
  {
    // Use Faust's declare name if available, otherwise class name
    return FAUSTCLASS;
  }

  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static constexpr mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {"Input", FAUST_INPUTS};
  }

  static constexpr mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {"Output", FAUST_OUTPUTS};
  }

  static constexpr std::size_t parameterCount() { return kMaxParameters; }

  static mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    // This needs to be filled in after construction
    // For now, return a default hidden parameter
    if (index < sParamCount)
    {
      return sParamInfos[index];
    }
    return mplug::ParameterInfo{
        .name = "",
        .shortName = "",
        .minValue = 0.0,
        .maxValue = 1.0,
        .defaultValue = 0.0,
        .flags = mplug::ParameterFlags::Hidden,
        .unit = mplug::ParameterUnit::Generic};
  }

  static constexpr bool hasEditor() { return false; }

  void prepare(double sampleRate, int /*maxBlockSize*/)
  {
    mDSP.init(static_cast<int>(sampleRate));

    // Update static parameter infos
    for (std::size_t i = 0; i < mParamCount; ++i)
    {
      const auto& p = mParamCollector.params[i];
      sParamInfos[i] = mplug::ParameterInfo{
          .name = extractShortName(p.name),
          .shortName = extractShortName(p.name),
          .minValue = p.min,
          .maxValue = p.max,
          .defaultValue = p.init,
          .flags = p.isButton ? (mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped) : mplug::ParameterFlags::Automatable,
          .unit = mplug::ParameterUnit::Generic};
    }
    sParamCount = mParamCount;

    // Mark remaining as hidden
    for (std::size_t i = mParamCount; i < kMaxParameters; ++i)
    {
      sParamInfos[i] = mplug::ParameterInfo{
          .name = "",
          .shortName = "",
          .minValue = 0.0,
          .maxValue = 1.0,
          .defaultValue = 0.0,
          .flags = mplug::ParameterFlags::Hidden,
          .unit = mplug::ParameterUnit::Generic};
    }
  }

  void reset()
  {
    mDSP.instanceClear();
  }

  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    // Sync parameters to Faust zones
    for (std::size_t i = 0; i < mParamCount; ++i)
    {
      if (mParamCollector.params[i].zone)
      {
        *mParamCollector.params[i].zone = static_cast<FAUSTFLOAT>(mParameterValues[i].load(std::memory_order_relaxed));
      }
    }

    const auto numFrames = static_cast<int>(outputs.getNumFrames());
    const auto numInputChannels = inputs.getNumChannels();
    const auto numOutputChannels = outputs.getNumChannels();

    // Set up buffer pointers
    mInputPtrs.resize(numInputChannels);
    mOutputPtrs.resize(numOutputChannels);

    for (std::size_t ch = 0; ch < numInputChannels; ++ch)
    {
      mInputPtrs[ch] = const_cast<float*>(inputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data);
    }

    for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
    {
      mOutputPtrs[ch] = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
    }

    mDSP.compute(numFrames, mInputPtrs.data(), mOutputPtrs.data());
  }

  double getParameterValue(std::size_t index) const
  {
    if (index < kMaxParameters)
    {
      return mParameterValues[index].load(std::memory_order_relaxed);
    }
    return 0.0;
  }

  void setParameterValue(std::size_t index, double value)
  {
    if (index < kMaxParameters)
    {
      mParameterValues[index].store(value, std::memory_order_relaxed);
    }
  }

private:
  mydsp mDSP;
  ParameterCollector<kMaxParameters> mParamCollector;
  std::size_t mParamCount = 0;
  std::array<std::atomic<double>, kMaxParameters> mParameterValues;
  std::vector<float*> mInputPtrs;
  std::vector<float*> mOutputPtrs;

  // Static storage for parameter info (shared across instances)
  static inline std::array<mplug::ParameterInfo, kMaxParameters> sParamInfos;
  static inline std::size_t sParamCount = 0;
};

// Verify concept satisfaction
static_assert(mplug::Plugin<FAUST_CLASS_NAME>, "Generated Faust plugin must satisfy the Plugin concept");
