#pragma once

#include <mplug/mplug_plugin.h>

#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/vst/ivstevents.h>
#include <pluginterfaces/vst/ivstparameterchanges.h>
#include <pluginterfaces/vst/vstspeaker.h>
#include <public.sdk/source/vst/vstsinglecomponenteffect.h>

#include <algorithm>
#include <cstring>
#include <vector>

namespace mplug::vst3
{

// Helper to convert channel count to VST3 speaker arrangement
inline Steinberg::Vst::SpeakerArrangement channelCountToSpeakerArrangement(int channelCount)
{
  using namespace Steinberg::Vst;
  switch (channelCount)
  {
    case 0:
      return SpeakerArr::kEmpty;
    case 1:
      return SpeakerArr::kMono;
    case 2:
      return SpeakerArr::kStereo;
    case 3:
      return SpeakerArr::k30Cine;
    case 4:
      return SpeakerArr::k40Music;
    case 5:
      return SpeakerArr::k50;
    case 6:
      return SpeakerArr::k51;
    case 7:
      return SpeakerArr::k70Music;
    case 8:
      return SpeakerArr::k71Music;
    default:
      // For higher channel counts, return stereo and let host negotiate
      return SpeakerArr::kStereo;
  }
}

// Helper to convert UTF-8 string to VST3 TChar (UTF-16)
inline void copyStringToTChar(const std::string_view& src, Steinberg::Vst::String128 dst)
{
  const auto len = std::min(src.size(), static_cast<std::size_t>(127));
  for (std::size_t i = 0; i < len; ++i)
  {
    dst[i] = static_cast<Steinberg::Vst::TChar>(static_cast<unsigned char>(src[i]));
  }
  dst[len] = 0;
}

template<Plugin PluginType>
class Vst3Adapter : public Steinberg::Vst::SingleComponentEffect
{
public:
  Vst3Adapter()
  {
    // Pre-allocate channel pointer arrays
    const auto inputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto outputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(inputChannels);
    mOutputChannelPointers.resize(outputChannels);
  }

  ~Vst3Adapter() override = default;

  //--- IPluginBase ---
  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override
  {
    auto result = SingleComponentEffect::initialize(context);
    if (result != Steinberg::kResultOk)
    {
      return result;
    }

    // Add audio buses from plugin definition
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      const auto busInfo = PluginType::inputBusInfo(i);
      Steinberg::Vst::String128 name;
      copyStringToTChar(busInfo.name, name);

      const auto arrangement = channelCountToSpeakerArrangement(busInfo.channelCount);
      const auto busType =
        (busInfo.isMain() && i == 0) ? Steinberg::Vst::kMain : Steinberg::Vst::kAux;
      const auto flags = busInfo.isOptional() ? 0 : Steinberg::Vst::BusInfo::kDefaultActive;

      addAudioInput(name, arrangement, busType, flags);
    }

    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      const auto busInfo = PluginType::outputBusInfo(i);
      Steinberg::Vst::String128 name;
      copyStringToTChar(busInfo.name, name);

      const auto arrangement = channelCountToSpeakerArrangement(busInfo.channelCount);
      const auto busType =
        (busInfo.isMain() && i == 0) ? Steinberg::Vst::kMain : Steinberg::Vst::kAux;
      const auto flags = busInfo.isOptional() ? 0 : Steinberg::Vst::BusInfo::kDefaultActive;

      addAudioOutput(name, arrangement, busType, flags);
    }

    // Add event buses for MIDI if plugin supports it
    if constexpr (processesMidi<PluginType>())
    {
      addEventInput(STR16("MIDI In"), 16, Steinberg::Vst::kMain,
                    Steinberg::Vst::BusInfo::kDefaultActive);
    }

    if constexpr (generatesMidi<PluginType>())
    {
      addEventOutput(STR16("MIDI Out"), 16, Steinberg::Vst::kMain,
                     Steinberg::Vst::BusInfo::kDefaultActive);
    }

    // Add parameters
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      const auto paramInfo = PluginType::parameterInfo(i);

      // Build flags
      Steinberg::int32 flags = 0;
      if (paramInfo.isAutomatable())
      {
        flags |= Steinberg::Vst::ParameterInfo::kCanAutomate;
      }
      if (paramInfo.isReadOnly())
      {
        flags |= Steinberg::Vst::ParameterInfo::kIsReadOnly;
      }
      if (paramInfo.isHidden())
      {
        flags |= Steinberg::Vst::ParameterInfo::kIsHidden;
      }
      if (paramInfo.isBypass())
      {
        flags |= Steinberg::Vst::ParameterInfo::kIsBypass;
      }

      // Calculate step count for stepped parameters
      Steinberg::int32 stepCount = 0;
      if (paramInfo.isStepped())
      {
        // For stepped parameters, calculate number of steps
        const auto range = paramInfo.maxValue - paramInfo.minValue;
        if (range > 0)
        {
          stepCount = static_cast<Steinberg::int32>(range);
        }
      }

      // Normalize default value
      const auto normalizedDefault = (paramInfo.defaultValue - paramInfo.minValue) /
                                     (paramInfo.maxValue - paramInfo.minValue);

      Steinberg::Vst::String128 title;
      copyStringToTChar(paramInfo.name, title);

      Steinberg::Vst::String128 shortTitle;
      if (!paramInfo.shortName.empty())
      {
        copyStringToTChar(paramInfo.shortName, shortTitle);
      }
      else
      {
        copyStringToTChar(paramInfo.name, shortTitle);
      }

      // Get unit string
      Steinberg::Vst::String128 units;
      units[0] = 0;
      switch (paramInfo.unit)
      {
        case ParameterUnit::Decibels:
          copyStringToTChar("dB", units);
          break;
        case ParameterUnit::Percent:
          copyStringToTChar("%", units);
          break;
        case ParameterUnit::Hertz:
          copyStringToTChar("Hz", units);
          break;
        case ParameterUnit::Milliseconds:
          copyStringToTChar("ms", units);
          break;
        case ParameterUnit::Seconds:
          copyStringToTChar("s", units);
          break;
        case ParameterUnit::Samples:
          copyStringToTChar("samples", units);
          break;
        case ParameterUnit::Semitones:
          copyStringToTChar("st", units);
          break;
        case ParameterUnit::Cents:
          copyStringToTChar("cents", units);
          break;
        case ParameterUnit::Octaves:
          copyStringToTChar("oct", units);
          break;
        default:
          break;
      }

      // Create parameter using RangeParameter for proper min/max conversion
      auto* param = new Steinberg::Vst::RangeParameter(
        title, static_cast<Steinberg::Vst::ParamID>(i), units, paramInfo.minValue, paramInfo.maxValue,
        paramInfo.defaultValue, stepCount, flags);
      param->setNormalized(normalizedDefault);
      parameters.addParameter(param);
    }

    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API terminate() override
  {
    return SingleComponentEffect::terminate();
  }

  //--- IComponent ---
  Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override
  {
    if (state)
    {
      mPlugin.prepare(processSetup.sampleRate, static_cast<int>(processSetup.maxSamplesPerBlock));
    }
    else
    {
      mPlugin.reset();
    }
    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override
  {
    if (!state)
    {
      return Steinberg::kResultFalse;
    }

    // Read magic number
    Steinberg::uint32 magic = 0;
    if (state->read(&magic, sizeof(magic)) != Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }
    if (magic != kStateMagic)
    {
      return Steinberg::kResultFalse;
    }

    // Read version
    Steinberg::uint32 version = 0;
    if (state->read(&version, sizeof(version)) != Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }
    if (version != 1)
    {
      return Steinberg::kResultFalse;
    }

    // Read parameter count
    Steinberg::uint32 paramCount = 0;
    if (state->read(&paramCount, sizeof(paramCount)) != Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }

    // Read parameter values
    const auto actualCount =
      std::min(static_cast<std::size_t>(paramCount), PluginType::parameterCount());
    for (std::size_t i = 0; i < actualCount; ++i)
    {
      double value = 0.0;
      if (state->read(&value, sizeof(value)) != Steinberg::kResultOk)
      {
        return Steinberg::kResultFalse;
      }
      mPlugin.setParameterValue(i, value);

      // Also update the parameter object
      const auto paramInfo = PluginType::parameterInfo(i);
      const auto normalized =
        (value - paramInfo.minValue) / (paramInfo.maxValue - paramInfo.minValue);
      setParamNormalized(static_cast<Steinberg::Vst::ParamID>(i), normalized);
    }

    // Skip extra parameters if state has more than plugin
    for (std::size_t i = actualCount; i < paramCount; ++i)
    {
      double value = 0.0;
      state->read(&value, sizeof(value));
    }

    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override
  {
    if (!state)
    {
      return Steinberg::kResultFalse;
    }

    // Write magic number
    const Steinberg::uint32 magic = kStateMagic;
    if (state->write(const_cast<Steinberg::uint32*>(&magic), sizeof(magic)) != Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }

    // Write version
    const Steinberg::uint32 version = 1;
    if (state->write(const_cast<Steinberg::uint32*>(&version), sizeof(version)) !=
        Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }

    // Write parameter count
    const Steinberg::uint32 paramCount = static_cast<Steinberg::uint32>(PluginType::parameterCount());
    if (state->write(const_cast<Steinberg::uint32*>(&paramCount), sizeof(paramCount)) !=
        Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
    }

    // Write each parameter value
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      double value = mPlugin.getParameterValue(i);
      if (state->write(&value, sizeof(value)) != Steinberg::kResultOk)
      {
        return Steinberg::kResultFalse;
      }
    }

    return Steinberg::kResultOk;
  }

  //--- IAudioProcessor ---
  Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) override
  {
    return SingleComponentEffect::setupProcessing(setup);
  }

  Steinberg::tresult PLUGIN_API setProcessing(Steinberg::TBool state) override
  {
    (void)state;
    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) override
  {
    // Only support 32-bit float processing
    if (symbolicSampleSize == Steinberg::Vst::kSample32)
    {
      return Steinberg::kResultOk;
    }
    return Steinberg::kResultFalse;
  }

  Steinberg::uint32 PLUGIN_API getLatencySamples() override
  {
    return 0;
  }

  Steinberg::uint32 PLUGIN_API getTailSamples() override
  {
    return Steinberg::Vst::kNoTail;
  }

  Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override
  {
    // Process parameter changes
    if (data.inputParameterChanges)
    {
      const auto paramCount = data.inputParameterChanges->getParameterCount();
      for (Steinberg::int32 i = 0; i < paramCount; ++i)
      {
        auto* queue = data.inputParameterChanges->getParameterData(i);
        if (!queue)
        {
          continue;
        }

        const auto paramId = queue->getParameterId();
        if (paramId >= PluginType::parameterCount())
        {
          continue;
        }

        const auto pointCount = queue->getPointCount();
        if (pointCount > 0)
        {
          // Get the last value in the queue (most recent)
          Steinberg::int32 sampleOffset = 0;
          Steinberg::Vst::ParamValue value = 0.0;
          if (queue->getPoint(pointCount - 1, sampleOffset, value) == Steinberg::kResultOk)
          {
            // Convert from normalized [0,1] to plain value
            const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(paramId));
            const auto plainValue =
              paramInfo.minValue + value * (paramInfo.maxValue - paramInfo.minValue);
            mPlugin.setParameterValue(static_cast<std::size_t>(paramId), plainValue);
          }
        }
      }
    }

    // Handle empty buffer case
    if (data.numSamples == 0)
    {
      return Steinberg::kResultOk;
    }

    // Build input buffer view
    const auto inputChannels =
      std::min(static_cast<std::size_t>(totalInputChannels<PluginType>()),
               getActiveInputChannels(data));
    for (std::size_t ch = 0; ch < inputChannels; ++ch)
    {
      const auto [busIndex, channelIndex] = getInputBusAndChannel(ch);
      if (busIndex < static_cast<std::size_t>(data.numInputs))
      {
        const auto& buffer = data.inputs[busIndex];
        if (channelIndex < static_cast<std::size_t>(buffer.numChannels) && buffer.channelBuffers32)
        {
          mInputChannelPointers[ch] = buffer.channelBuffers32[channelIndex];
        }
        else
        {
          mInputChannelPointers[ch] = nullptr;
        }
      }
      else
      {
        mInputChannelPointers[ch] = nullptr;
      }
    }

    // Build output buffer view
    const auto outputChannels =
      std::min(static_cast<std::size_t>(totalOutputChannels<PluginType>()),
               getActiveOutputChannels(data));
    for (std::size_t ch = 0; ch < outputChannels; ++ch)
    {
      const auto [busIndex, channelIndex] = getOutputBusAndChannel(ch);
      if (busIndex < static_cast<std::size_t>(data.numOutputs))
      {
        auto& buffer = data.outputs[busIndex];
        if (channelIndex < static_cast<std::size_t>(buffer.numChannels) && buffer.channelBuffers32)
        {
          mOutputChannelPointers[ch] = buffer.channelBuffers32[channelIndex];
        }
        else
        {
          mOutputChannelPointers[ch] = nullptr;
        }
      }
      else
      {
        mOutputChannelPointers[ch] = nullptr;
      }
    }

    // Create choc buffer views
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const float* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(inputChannels),
      static_cast<choc::buffer::FrameCount>(data.numSamples));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(), static_cast<choc::buffer::ChannelCount>(outputChannels),
      static_cast<choc::buffer::FrameCount>(data.numSamples));

    // Process audio
    mPlugin.process(inputView, outputView);

    return Steinberg::kResultOk;
  }

private:
  static constexpr Steinberg::uint32 kStateMagic = 0x4D504C47;  // "MPLG"

  std::size_t getActiveInputChannels(const Steinberg::Vst::ProcessData& data) const
  {
    std::size_t total = 0;
    for (Steinberg::int32 i = 0; i < data.numInputs; ++i)
    {
      total += static_cast<std::size_t>(data.inputs[i].numChannels);
    }
    return total;
  }

  std::size_t getActiveOutputChannels(const Steinberg::Vst::ProcessData& data) const
  {
    std::size_t total = 0;
    for (Steinberg::int32 i = 0; i < data.numOutputs; ++i)
    {
      total += static_cast<std::size_t>(data.outputs[i].numChannels);
    }
    return total;
  }

  std::pair<std::size_t, std::size_t> getInputBusAndChannel(std::size_t flatChannel) const
  {
    std::size_t accumulated = 0;
    for (std::size_t bus = 0; bus < PluginType::inputBusCount(); ++bus)
    {
      const auto channels = static_cast<std::size_t>(PluginType::inputBusInfo(bus).channelCount);
      if (flatChannel < accumulated + channels)
      {
        return {bus, flatChannel - accumulated};
      }
      accumulated += channels;
    }
    return {0, 0};
  }

  std::pair<std::size_t, std::size_t> getOutputBusAndChannel(std::size_t flatChannel) const
  {
    std::size_t accumulated = 0;
    for (std::size_t bus = 0; bus < PluginType::outputBusCount(); ++bus)
    {
      const auto channels = static_cast<std::size_t>(PluginType::outputBusInfo(bus).channelCount);
      if (flatChannel < accumulated + channels)
      {
        return {bus, flatChannel - accumulated};
      }
      accumulated += channels;
    }
    return {0, 0};
  }

  PluginType mPlugin;
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
};

}  // namespace mplug::vst3
