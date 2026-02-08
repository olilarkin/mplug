#pragma once

#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>

#include "AAX_CMonolithicParameters.h"
#include "AAX_CLinearTaperDelegate.h"
#include "AAX_CNumberDisplayDelegate.h"
#include "AAX_CParameter.h"
#include "AAX_CString.h"
#include "AAX_IMIDINode.h"
#include "AAX_IController.h"
#include "AAX_Enums.h"

#include <algorithm>
#include <cstring>
#include <string>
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

template<Plugin PluginType>
class AaxAdapter : public AAX_CMonolithicParameters
{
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
        AAX_CNumberDisplayDelegate<double, 2>(),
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

      int32_t bufferSize = 1024;
      Controller()->GetSignalLatency(&bufferSize);  // Use max buffer size hint
      // AAX doesn't directly expose max buffer size; use numSamples from first call
      bufferSize = *(ioRenderInfo->mNumSamples);

      mPlugin.prepare(static_cast<double>(sampleRate), bufferSize);
      allocateScratchBuffers(static_cast<std::size_t>(bufferSize));
      mPrepared = true;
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

    // Build input buffer view
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto inputChannels = std::min(hostInputChannels, maxInputChannels);

    for (std::size_t ch = 0; ch < inputChannels; ++ch)
    {
      mInputChannelPointers[ch] = ioRenderInfo->mAudioInputs[ch];
    }
    // Fill remaining declared channels with silence
    for (std::size_t ch = inputChannels; ch < maxInputChannels; ++ch)
    {
      mInputChannelPointers[ch] = mSilenceBuffer.data();
    }

    // Build output buffer view
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    const auto outputChannels = std::min(hostOutputChannels, maxOutputChannels);

    for (std::size_t ch = 0; ch < outputChannels; ++ch)
    {
      mOutputChannelPointers[ch] = ioRenderInfo->mAudioOutputs[ch];
    }
    // Fill remaining declared channels with discard buffer
    for (std::size_t ch = outputChannels; ch < maxOutputChannels; ++ch)
    {
      mOutputChannelPointers[ch] = mDiscardBuffer.data();
    }

    // Create choc buffer views
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const float* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(maxInputChannels),
      static_cast<choc::buffer::FrameCount>(numSamples));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(),
      static_cast<choc::buffer::ChannelCount>(maxOutputChannels),
      static_cast<choc::buffer::FrameCount>(numSamples));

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

    // Process audio
    if constexpr (hasMidiProcess<PluginType>())
    {
      mPlugin.process(inputView, outputView, MidiEventsView{mMidiEvents});
    }
    else
    {
      mPlugin.process(inputView, outputView);
    }
  }

  // State management using MPLUG binary format (shared with CLAP/VST3)
  AAX_Result GetChunkSize(AAX_CTypeID chunkID, uint32_t* oSize) const override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::GetChunkSize(chunkID, oSize);
    }

    // magic + version + paramCount + N * double
    *oSize = static_cast<uint32_t>(
      sizeof(uint32_t) +      // magic
      sizeof(uint32_t) +      // version
      sizeof(uint32_t) +      // param count
      PluginType::parameterCount() * sizeof(double));

    return AAX_SUCCESS;
  }

  AAX_Result GetChunk(AAX_CTypeID chunkID, AAX_SPlugInChunk* oChunk) const override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::GetChunk(chunkID, oChunk);
    }

    auto* data = reinterpret_cast<uint8_t*>(oChunk->fData);
    std::size_t offset = 0;

    // Write magic
    const uint32_t magic = kStateMagic;
    std::memcpy(data + offset, &magic, sizeof(magic));
    offset += sizeof(magic);

    // Write version
    const uint32_t version = 1;
    std::memcpy(data + offset, &version, sizeof(version));
    offset += sizeof(version);

    // Write parameter count
    const uint32_t paramCount = static_cast<uint32_t>(PluginType::parameterCount());
    std::memcpy(data + offset, &paramCount, sizeof(paramCount));
    offset += sizeof(paramCount);

    // Write parameter values
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      const double value = mPlugin.getParameterValue(i);
      std::memcpy(data + offset, &value, sizeof(value));
      offset += sizeof(value);
    }

    oChunk->fSize = static_cast<int32_t>(offset);
    return AAX_SUCCESS;
  }

  AAX_Result SetChunk(AAX_CTypeID chunkID, const AAX_SPlugInChunk* iChunk) override
  {
    if (chunkID != kChunkID)
    {
      return AAX_CMonolithicParameters::SetChunk(chunkID, iChunk);
    }

    const auto* data = reinterpret_cast<const uint8_t*>(iChunk->fData);
    std::size_t offset = 0;

    // Read magic
    uint32_t magic = 0;
    std::memcpy(&magic, data + offset, sizeof(magic));
    offset += sizeof(magic);
    if (magic != kStateMagic)
    {
      return AAX_ERROR_INVALID_CHUNK_ID;
    }

    // Read version
    uint32_t version = 0;
    std::memcpy(&version, data + offset, sizeof(version));
    offset += sizeof(version);
    if (version != 1)
    {
      return AAX_ERROR_INVALID_CHUNK_ID;
    }

    // Read parameter count
    uint32_t paramCount = 0;
    std::memcpy(&paramCount, data + offset, sizeof(paramCount));
    offset += sizeof(paramCount);

    // Read parameter values
    const auto actualCount = std::min(static_cast<std::size_t>(paramCount), PluginType::parameterCount());
    for (std::size_t i = 0; i < actualCount; ++i)
    {
      double value = 0.0;
      std::memcpy(&value, data + offset, sizeof(value));
      offset += sizeof(value);
      mPlugin.setParameterValue(i, value);

      // Also update the AAX parameter manager
      if (i < mParamIds.size())
      {
        SetParameterNormalizedValue(mParamIds[i].c_str(),
          (value - PluginType::parameterInfo(i).minValue) /
          (PluginType::parameterInfo(i).maxValue - PluginType::parameterInfo(i).minValue));
      }
    }

    // Skip extra parameters
    for (std::size_t i = actualCount; i < paramCount; ++i)
    {
      offset += sizeof(double);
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
  static constexpr uint32_t kStateMagic = 0x4D504C47;  // "MPLG"
  static constexpr AAX_CTypeID kChunkID = 'MPlg';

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
};

}  // namespace mplug::aax
