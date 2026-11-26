#pragma once

#include <mplug/mplug_parameter_format.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include "AAX_CMonolithicParameters.h"
#include "AAX_CLinearTaperDelegate.h"
#include "AAX_IDisplayDelegate.h"
#include "AAX_CParameter.h"
#include "AAX_CString.h"
#include "AAX_IMIDINode.h"
#include "AAX_IController.h"
#include "AAX_ITransport.h"
#include "AAX_Enums.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace mplug::aax
{

// Map channel count to AAX stem format
inline AAX_EStemFormat channelCountToStemFormat(int channelCount)
{
  switch (channelCount)
  {
    case 0:
      return AAX_eStemFormat_None;
    case 1:
      return AAX_eStemFormat_Mono;
    case 2:
      return AAX_eStemFormat_Stereo;
    case 3:
      return AAX_eStemFormat_LCR;
    case 4:
      return AAX_eStemFormat_Quad;
    case 5:
      return AAX_eStemFormat_5_0;
    case 6:
      return AAX_eStemFormat_5_1;
    case 7:
      return AAX_eStemFormat_6_1;
    case 8:
      return AAX_eStemFormat_7_1_DTS;
    default:
      return AAX_eStemFormat_Stereo;
  }
}

// Custom taper delegate that maps MPLUG parameter [min, max] range
class MPlugTaperDelegate : public AAX_ITaperDelegate<double>
{
public:
  MPlugTaperDelegate(double minValue, double maxValue, bool stepped)
    : mMinValue(minValue)
    , mMaxValue(maxValue)
    , mStepped(stepped)
  {
  }

  MPlugTaperDelegate* Clone() const override { return new MPlugTaperDelegate(*this); }

  double GetMinimumValue() const override { return mMinValue; }
  double GetMaximumValue() const override { return mMaxValue; }

  double ConstrainRealValue(double value) const override
  {
    if (mStepped)
    {
      value = std::floor(value + 0.5);
    }
    return std::clamp(value, mMinValue, mMaxValue);
  }

  double NormalizedToReal(double normalizedValue) const override
  {
    double realValue = normalizedValue * (mMaxValue - mMinValue) + mMinValue;
    return ConstrainRealValue(realValue);
  }

  double RealToNormalized(double realValue) const override
  {
    realValue = ConstrainRealValue(realValue);
    if (mMaxValue == mMinValue)
    {
      return 0.5;
    }
    return (realValue - mMinValue) / (mMaxValue - mMinValue);
  }

private:
  double mMinValue;
  double mMaxValue;
  bool mStepped;
};

// Display delegate that renders parameter values with mplug::formatParameterValue(),
// so Pro Tools shows the same readout (value strings, precision, unit) as every other format.
template<Plugin PluginType>
class MPlugDisplayDelegate : public AAX_IDisplayDelegate<double>
{
public:
  explicit MPlugDisplayDelegate(std::size_t parameterIndex)
    : mParameterIndex(parameterIndex)
  {
  }

  MPlugDisplayDelegate* Clone() const override { return new MPlugDisplayDelegate(*this); }

  bool ValueToString(double value, AAX_CString* valueString) const override
  {
    char buffer[64];
    if (formatParameterValue(PluginType::parameterInfo(mParameterIndex), value, buffer) < 0)
    {
      return false;
    }
    valueString->Set(buffer);
    return true;
  }

  bool ValueToString(double value, int32_t maxNumChars, AAX_CString* valueString) const override
  {
    // Short control-surface displays: drop the unit label before truncating the number.
    const auto info = PluginType::parameterInfo(mParameterIndex);
    char buffer[64];
    int written = formatParameterValue(info, value, buffer);
    if (written > maxNumChars)
    {
      written = formatParameterValue(info, value, buffer, UnitLabel::Omit);
    }
    if (written < 0)
    {
      return false;
    }
    if (maxNumChars >= 0 && written > maxNumChars)
    {
      buffer[maxNumChars] = '\0';
    }
    valueString->Set(buffer);
    return true;
  }

  bool StringToValue(const AAX_CString& valueString, double* value) const override
  {
    return parseAndClampParameterValue(valueString.Get(), PluginType::parameterInfo(mParameterIndex), *value);
  }

private:
  std::size_t mParameterIndex;
};

template<Plugin PluginType>
class AaxAdapter : public AAX_CMonolithicParameters
{
  using Sample = SampleTypeOf<PluginType>;

public:
  AaxAdapter()
    : AAX_CMonolithicParameters()
  {
    MPLUG_RTSAN_INIT();

    // Pre-allocate channel pointer arrays for maximum configuration
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);
  }

  ~AaxAdapter() override = default;

  static AAX_CEffectParameters* AAX_CALLBACK Create()
  {
    return new AaxAdapter<PluginType>();
  }

  // Access plugin instance (used by GUI adapter)
  PluginType& getPlugin() { return mPlugin; }

  AAX_Result EffectInit() override
  {
    // Create parameters from plugin definition
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      const auto paramInfo = PluginType::parameterInfo(i);

      // Generate string ID for AAX (must be unique, max 31 chars)
      std::string paramIdStr = std::to_string(i);
      mParamIds.push_back(paramIdStr);

      auto* param = new AAX_CParameter<double>(
        mParamIds.back().c_str(),
        AAX_CString(std::string(paramInfo.name).c_str()),
        paramInfo.defaultValue,
        MPlugTaperDelegate(paramInfo.minValue, paramInfo.maxValue, paramInfo.isStepped()),
        MPlugDisplayDelegate<PluginType>(i),
        paramInfo.isAutomatable());

      if (paramInfo.isStepped())
      {
        const auto steps = static_cast<int32_t>(paramInfo.maxValue - paramInfo.minValue);
        if (steps > 0)
        {
          param->SetNumberOfSteps(steps + 1);
          param->SetType(AAX_eParameterType_Discrete);
        }
      }

      mParameterManager.AddParameter(param);

      // Add automatable parameters to synchronization
      if (paramInfo.isAutomatable())
      {
        AddSynchronizedParameter(*param);
      }
    }

    // Create master bypass parameter
    if constexpr (hasBypassParameter<PluginType>())
    {
      // Plugin already has a bypass parameter - bypass is handled via the plugin's own parameter
    }
    else
    {
      // AAX handles bypass itself via the CanBypass property
    }

    return AAX_SUCCESS;
  }

  void RenderAudio(AAX_SInstrumentRenderInfo* ioRenderInfo, const TParamValPair* inSynchronizedParamValues[], int32_t inNumSynchronizedParamValues) override
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

    // Lazy initialization: call prepare on first render
    if (!mPrepared)
    {
      AAX_CSampleRate sampleRate = 44100;
      Controller()->GetSampleRate(&sampleRate);

      // AAX doesn't directly expose max buffer size; use numSamples from first call
      int32_t bufferSize = *(ioRenderInfo->mNumSamples);

      mPlugin.prepare(static_cast<double>(sampleRate), bufferSize);
      allocateScratchBuffers(static_cast<std::size_t>(bufferSize));
      mPrepared = true;

      // Report plugin latency to Pro Tools
      if constexpr (latency<PluginType>() > 0)
      {
        Controller()->SetSignalLatency(static_cast<int32_t>(latency<PluginType>()));
      }
    }

    // Apply synchronized parameter values
    for (int32_t i = 0; i < inNumSynchronizedParamValues; ++i)
    {
      const TParamValPair* pair = inSynchronizedParamValues[i];
      if (!pair)
      {
        continue;
      }

      // Find parameter index from ID
      const char* paramId = pair->first;
      for (std::size_t idx = 0; idx < mParamIds.size(); ++idx)
      {
        if (std::strcmp(paramId, mParamIds[idx].c_str()) == 0)
        {
          double value = 0.0;
          if (pair->second && pair->second->GetValueAsDouble(&value))
          {
            mPlugin.setParameterValue(idx, value);
          }
          break;
        }
      }
    }

    const int32_t numSamples = *(ioRenderInfo->mNumSamples);
    if (numSamples == 0)
    {
      return;
    }

    // Hand the host transport (tempo, play state, song position) to the plugin
    if constexpr (receivesTransport<PluginType>())
    {
      mPlugin.setTransport(makeTransportInfo());
    }

    // Ensure scratch buffers are large enough
    if (static_cast<std::size_t>(numSamples) > mScratchBufferSize)
    {
      allocateScratchBuffers(static_cast<std::size_t>(numSamples));
    }

    // Get stem formats to determine channel counts
    AAX_EStemFormat inputStemFormat = AAX_eStemFormat_None;
    AAX_EStemFormat outputStemFormat = AAX_eStemFormat_None;
    Controller()->GetInputStemFormat(&inputStemFormat);
    Controller()->GetOutputStemFormat(&outputStemFormat);

    const auto hostInputChannels = static_cast<std::size_t>(AAX_STEM_FORMAT_CHANNEL_COUNT(inputStemFormat));
    const auto hostOutputChannels = static_cast<std::size_t>(AAX_STEM_FORMAT_CHANNEL_COUNT(outputStemFormat));

    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto inputChannels = std::min(hostInputChannels, maxInputChannels);
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    const auto outputChannels = std::min(hostOutputChannels, maxOutputChannels);

    // Process MIDI events from input node
    if constexpr (processesMidi<PluginType>())
    {
      mMidiEvents.clear();

      if (ioRenderInfo->mInputNode)
      {
        AAX_CMidiStream* midiBuffer = ioRenderInfo->mInputNode->GetNodeBuffer();
        if (midiBuffer)
        {
          for (uint32_t p = 0; p < midiBuffer->mBufferSize; ++p)
          {
            const AAX_CMidiPacket& packet = midiBuffer->mBuffer[p];
            if (packet.mLength < 1)
            {
              continue;
            }

            const uint8_t status = packet.mData[0] & 0xF0;
            const uint8_t channel = packet.mData[0] & 0x0F;
            const auto sampleOffset = static_cast<int32_t>(packet.mTimestamp);

            if (status == 0x90 && packet.mLength >= 3 && packet.mData[2] > 0)
            {
              mMidiEvents.push_back(MidiEvent::noteOn(
                channel, packet.mData[1], packet.mData[2] / 127.0f, sampleOffset));
            }
            else if (status == 0x80 || (status == 0x90 && packet.mLength >= 3 && packet.mData[2] == 0))
            {
              const float velocity = (packet.mLength >= 3) ? packet.mData[2] / 127.0f : 0.0f;
              mMidiEvents.push_back(MidiEvent::noteOff(
                channel, packet.mData[1], velocity, sampleOffset));
            }
            else if (status == 0xB0 && packet.mLength >= 3)
            {
              mMidiEvents.push_back(MidiEvent::controlChange(
                channel, packet.mData[1], packet.mData[2] / 127.0f, sampleOffset));
            }
            else if (status == 0xE0 && packet.mLength >= 3)
            {
              int pitchBend = (packet.mData[2] << 7) | packet.mData[1];
              float normalized = (pitchBend - 8192) / 8192.0f;
              mMidiEvents.push_back(MidiEvent::pitchBendEvent(
                channel, normalized, sampleOffset));
            }
          }
        }
      }
    }

    if constexpr (std::is_same_v<Sample, float>)
    {
      // Float plugin — zero-copy path using AAX host buffers
      for (std::size_t ch = 0; ch < inputChannels; ++ch)
        mInputChannelPointers[ch] = ioRenderInfo->mAudioInputs[ch];
      for (std::size_t ch = inputChannels; ch < maxInputChannels; ++ch)
        mInputChannelPointers[ch] = mSilenceBuffer.data();

      for (std::size_t ch = 0; ch < outputChannels; ++ch)
        mOutputChannelPointers[ch] = ioRenderInfo->mAudioOutputs[ch];
      for (std::size_t ch = outputChannels; ch < maxOutputChannels; ++ch)
        mOutputChannelPointers[ch] = mDiscardBuffer.data();

      auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const float* const*>(mInputChannelPointers.data()),
        static_cast<choc::buffer::ChannelCount>(maxInputChannels),
        static_cast<choc::buffer::FrameCount>(numSamples));

      auto outputView = choc::buffer::createChannelArrayView(
        mOutputChannelPointers.data(),
        static_cast<choc::buffer::ChannelCount>(maxOutputChannels),
        static_cast<choc::buffer::FrameCount>(numSamples));

      if constexpr (hasMidiProcess<PluginType>())
        mPlugin.process(inputView, outputView, MidiEventsView{mMidiEvents});
      else
        mPlugin.process(inputView, outputView);
    }
    else
    {
      // Double plugin — convert float→double, process, convert double→float
      const auto frames = static_cast<std::size_t>(numSamples);

      mConvInputBuffer.resize(maxInputChannels * frames);
      mConvOutputBuffer.resize(maxOutputChannels * frames);
      mConvInputPointers.resize(maxInputChannels);
      mConvOutputPointers.resize(maxOutputChannels);

      for (std::size_t ch = 0; ch < inputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        const auto* src = ioRenderInfo->mAudioInputs[ch];
        for (std::size_t i = 0; i < frames; ++i)
          dst[i] = static_cast<Sample>(src[i]);
      }
      for (std::size_t ch = inputChannels; ch < maxInputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      for (std::size_t ch = 0; ch < maxOutputChannels; ++ch)
      {
        auto* dst = mConvOutputBuffer.data() + ch * frames;
        mConvOutputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const Sample* const*>(mConvInputPointers.data()),
        static_cast<choc::buffer::ChannelCount>(maxInputChannels),
        static_cast<choc::buffer::FrameCount>(numSamples));

      auto outputView = choc::buffer::createChannelArrayView(
        mConvOutputPointers.data(),
        static_cast<choc::buffer::ChannelCount>(maxOutputChannels),
        static_cast<choc::buffer::FrameCount>(numSamples));

      if constexpr (hasMidiProcess<PluginType>())
        mPlugin.process(inputView, outputView, MidiEventsView{mMidiEvents});
      else
        mPlugin.process(inputView, outputView);

      // Convert double output back to float
      for (std::size_t ch = 0; ch < outputChannels; ++ch)
      {
        const auto* src = mConvOutputBuffer.data() + ch * frames;
        auto* out = ioRenderInfo->mAudioOutputs[ch];
        for (std::size_t i = 0; i < frames; ++i)
          out[i] = static_cast<float>(src[i]);
      }
    }
  }

  // State management
  AAX_Result GetChunkSize(AAX_CTypeID chunkID, uint32_t* oSize) const override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::GetChunkSize(chunkID, oSize);
    }

    mCachedStateBlob = mplug::serializeState(mPlugin);
    *oSize = static_cast<uint32_t>(mCachedStateBlob.size());
    return AAX_SUCCESS;
  }

  AAX_Result GetChunk(AAX_CTypeID chunkID, AAX_SPlugInChunk* oChunk) const override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::GetChunk(chunkID, oChunk);
    }

    std::memcpy(oChunk->fData, mCachedStateBlob.data(), mCachedStateBlob.size());
    oChunk->fSize = static_cast<int32_t>(mCachedStateBlob.size());
    return AAX_SUCCESS;
  }

  AAX_Result SetChunk(AAX_CTypeID chunkID, const AAX_SPlugInChunk* iChunk) override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::SetChunk(chunkID, iChunk);
    }

    const auto* data = reinterpret_cast<const uint8_t*>(iChunk->fData);
    const auto size = static_cast<std::size_t>(iChunk->fSize);

    if (!mplug::deserializeState(mPlugin, data, size))
    {
      return AAX_ERROR_INVALID_CHUNK_ID;
    }

    // Sync AAX parameter manager from plugin state
    for (std::size_t i = 0; i < PluginType::parameterCount() && i < mParamIds.size(); ++i)
    {
      const auto value = mPlugin.getParameterValue(i);
      const auto paramInfo = PluginType::parameterInfo(i);
      SetParameterNormalizedValue(mParamIds[i].c_str(),
        (value - paramInfo.minValue) / (paramInfo.maxValue - paramInfo.minValue));
    }

    return AAX_SUCCESS;
  }

  AAX_Result GetNumberOfChunks(int32_t* oNumChunks) const override
  {
    *oNumChunks = 1;
    return AAX_SUCCESS;
  }

  AAX_Result GetChunkIDFromIndex(int32_t index, AAX_CTypeID* oChunkID) const override
  {
    if (index == 0)
    {
      *oChunkID = kChunkID;
      return AAX_SUCCESS;
    }
    return AAX_ERROR_INVALID_CHUNK_INDEX;
  }

  AAX_Result NotificationReceived(AAX_CTypeID notificationType, const void* notificationData, uint32_t notificationDataSize) override
  {
    if (notificationType == AAX_eNotificationEvent_PresetOpened)
    {
      // Re-prepare after preset load
      mPrepared = false;
    }
    return AAX_CMonolithicParameters::NotificationReceived(notificationType, notificationData, notificationDataSize);
  }

private:
  static constexpr AAX_CTypeID kChunkID = 'MPlg';

  // Query Pro Tools' transport and convert it to mplug's format-neutral
  // TransportInfo. Each field is only filled in when its query succeeds.
  TransportInfo makeTransportInfo() const
  {
    TransportInfo info;

    const AAX_ITransport* transport = Transport();
    if (transport == nullptr)
    {
      return info;
    }

    bool playing = false;
    if (transport->IsTransportPlaying(&playing) == AAX_SUCCESS)
    {
      info.isPlaying = playing;
    }

    double tempo = 0.0;
    if (transport->GetCurrentTempo(&tempo) == AAX_SUCCESS)
    {
      info.tempo = tempo;
    }

    int32_t numerator = 0;
    int32_t denominator = 0;
    if (transport->GetCurrentMeter(&numerator, &denominator) == AAX_SUCCESS)
    {
      info.timeSignature = TimeSignature{static_cast<int>(numerator), static_cast<int>(denominator)};
    }

    // Pro Tools reports musical positions in ticks; convert to quarter notes
    uint32_t ticksPerQuarter = 0;
    if (transport->GetTicksPerQuarter(&ticksPerQuarter) != AAX_SUCCESS || ticksPerQuarter == 0)
    {
      ticksPerQuarter = 960000;
    }
    const auto beats = [ticksPerQuarter](int64_t ticks) { return static_cast<double>(ticks) / static_cast<double>(ticksPerQuarter); };

    // The native sample location is the position of this callback's buffers, and
    // is only reported during playback.
    int64_t sampleLocation = 0;
    const bool haveSampleLocation = transport->GetCurrentNativeSampleLocation(&sampleLocation) == AAX_SUCCESS;

    // Convert that location to ticks, so the beat position describes the same
    // audio as the sample position: under delay compensation the transport
    // counter can be elsewhere. Fall back to the counter when stopped.
    int64_t tickPosition = 0;
    if (haveSampleLocation && transport->GetCustomTickPosition(&tickPosition, sampleLocation) == AAX_SUCCESS)
    {
      info.positionBeats = beats(tickPosition);
    }
    else if (transport->GetCurrentTickPosition(&tickPosition) == AAX_SUCCESS)
    {
      info.positionBeats = beats(tickPosition);
    }

    bool looping = false;
    int64_t loopStartTick = 0;
    int64_t loopEndTick = 0;
    if (transport->GetCurrentLoopPosition(&looping, &loopStartTick, &loopEndTick) == AAX_SUCCESS)
    {
      info.isLooping = looping;
      info.loopStartBeats = beats(loopStartTick);
      info.loopEndBeats = beats(loopEndTick);
    }

    if (haveSampleLocation)
    {
      info.positionSamples = sampleLocation;

      AAX_CSampleRate sampleRate = 0;
      if (Controller()->GetSampleRate(&sampleRate) == AAX_SUCCESS && sampleRate > 0)
      {
        info.positionSeconds = static_cast<double>(sampleLocation) / static_cast<double>(sampleRate);
      }
    }

    return info;
  }
  mutable std::vector<uint8_t> mCachedStateBlob;

  // Helper to check if a plugin has a bypass parameter
  template<Plugin T>
  static constexpr bool hasBypassParameter()
  {
    for (std::size_t i = 0; i < T::parameterCount(); ++i)
    {
      if (T::parameterInfo(i).isBypass())
      {
        return true;
      }
    }
    return false;
  }

  void allocateScratchBuffers(std::size_t numSamples)
  {
    mScratchBufferSize = numSamples;
    mSilenceBuffer.assign(numSamples, 0.0f);
    mDiscardBuffer.assign(numSamples, 0.0f);
  }

  PluginType mPlugin;
  bool mPrepared = false;
  std::size_t mScratchBufferSize = 0;

  // Parameter ID strings (AAX uses const char* IDs)
  std::vector<std::string> mParamIds;

  // MIDI events for current block
  std::vector<MidiEvent> mMidiEvents;

  // Channel pointer arrays for building buffer views
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;

  // Scratch buffers for missing channels
  std::vector<float> mSilenceBuffer;
  std::vector<float> mDiscardBuffer;

  // Conversion buffers for double plugins (AAX SDK is float-only)
  std::vector<Sample> mConvInputBuffer;
  std::vector<Sample> mConvOutputBuffer;
  std::vector<const Sample*> mConvInputPointers;
  std::vector<Sample*> mConvOutputPointers;
};

}  // namespace mplug::aax
