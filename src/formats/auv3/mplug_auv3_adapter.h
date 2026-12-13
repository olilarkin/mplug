#pragma once

#include <mplug/mplug_automation.h>
#include <mplug/mplug_midi.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include <AudioToolbox/AudioToolbox.h>
#include <AVFAudio/AVFAudio.h>
#include <choc/audio/choc_SampleBuffers.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <vector>

namespace mplug::auv3
{

// Buffered audio bus for managing AUv3 input/output
class BufferedAudioBus
{
public:
  void allocate(AVAudioFormat* format, AUAudioFrameCount maxFrames)
  {
    mMaxFrames = maxFrames;
    mChannelCount = format.channelCount;

    mPcmBuffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:maxFrames];
    mOriginalBufferList = mPcmBuffer.mutableAudioBufferList;

    mBus = [[AUAudioUnitBus alloc] initWithFormat:format error:nil];
    mBus.maximumChannelCount = mChannelCount;
  }

  void deallocate()
  {
    mPcmBuffer = nil;
    mOriginalBufferList = nullptr;
  }

  AUAudioUnitBus* bus() const { return mBus; }
  AudioBufferList* mutableAudioBufferList() const { return mOriginalBufferList; }
  AUAudioFrameCount maxFrames() const { return mMaxFrames; }
  AVAudioChannelCount channelCount() const { return mChannelCount; }

protected:
  AUAudioUnitBus* mBus = nil;
  AVAudioPCMBuffer* mPcmBuffer = nil;
  AudioBufferList* mOriginalBufferList = nullptr;
  AUAudioFrameCount mMaxFrames = 0;
  AVAudioChannelCount mChannelCount = 0;
};

class BufferedInputBus : public BufferedAudioBus
{
public:
  AUAudioUnitStatus pullInput(AudioUnitRenderActionFlags* actionFlags,
                              const AudioTimeStamp* timestamp,
                              AUAudioFrameCount frameCount,
                              NSInteger inputBusNumber,
                              AURenderPullInputBlock pullInputBlock)
  {
    if (!pullInputBlock)
    {
      return kAudioUnitErr_NoConnection;
    }

    // Prepare the buffer list
    prepareInputBufferList(frameCount);

    return pullInputBlock(actionFlags, timestamp, frameCount, inputBusNumber, mOriginalBufferList);
  }

private:
  void prepareInputBufferList(AUAudioFrameCount frameCount)
  {
    const auto byteSize = static_cast<UInt32>(frameCount * sizeof(float));

    for (UInt32 i = 0; i < mOriginalBufferList->mNumberBuffers; ++i)
    {
      mOriginalBufferList->mBuffers[i].mDataByteSize = byteSize;
    }
  }
};

class BufferedOutputBus : public BufferedAudioBus
{
public:
  void prepareOutputBufferList(AudioBufferList* outBufferList,
                               AUAudioFrameCount frameCount,
                               bool zeroFill)
  {
    const auto byteSize = static_cast<UInt32>(frameCount * sizeof(float));

    for (UInt32 i = 0; i < outBufferList->mNumberBuffers; ++i)
    {
      outBufferList->mBuffers[i].mDataByteSize = byteSize;

      // If the host didn't provide buffers, use ours
      if (outBufferList->mBuffers[i].mData == nullptr)
      {
        outBufferList->mBuffers[i].mData = mOriginalBufferList->mBuffers[i].mData;
      }

      if (zeroFill)
      {
        std::memset(outBufferList->mBuffers[i].mData, 0, byteSize);
      }
    }
  }
};

// C++ template adapter that bridges MPlug Plugin to AUv3
template<Plugin PluginType>
class AUv3Adapter
{
  using Sample = SampleTypeOf<PluginType>;

public:
  AUv3Adapter()
  {
    MPLUG_RTSAN_INIT();
  }
  ~AUv3Adapter() = default;

  // Non-copyable
  AUv3Adapter(const AUv3Adapter&) = delete;
  AUv3Adapter& operator=(const AUv3Adapter&) = delete;

  void prepare(double sampleRate, AUAudioFrameCount maxFrames)
  {
    mSampleRate = sampleRate;
    mMaxFrames = maxFrames;

    // Pre-allocate scratch buffers
    const auto inputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto outputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());

    mInputChannelPointers.resize(inputChannels);
    mOutputChannelPointers.resize(outputChannels);

    // Sized here so the render thread never allocates when collecting MIDI
    if constexpr (processesMidi<PluginType>())
    {
      mMidiEvents.reserve(kMaxMidiEventsPerBlock);
    }

    mAutomation.setSampleRate(sampleRate);
    mPlugin.prepare(sampleRate, static_cast<int>(maxFrames));
  }

  void reset()
  {
    mAutomation.clear();
    mPlugin.reset();
  }

  // The host's musical context / transport state blocks, captured by the audio
  // unit in allocateRenderResources (and cleared with nil on deallocate) so the
  // render thread never touches Objective-C properties.
  void setHostTransportBlocks(AUHostMusicalContextBlock musicalContextBlock, AUHostTransportStateBlock transportStateBlock)
  {
    mMusicalContextBlock = musicalContextBlock;
    mTransportStateBlock = transportStateBlock;
  }

  void processWithEvents(const AudioTimeStamp* timestamp,
                         AUAudioFrameCount frameCount,
                         const AURenderEvent* eventListHead,
                         AudioBufferList* inputBufferList,
                         AudioBufferList* outputBufferList)
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

    // Start this block's MIDI event list afresh
    mMidiEvents.clear();
    mCurrentFrameCount = frameCount;

    // Collect events: parameter changes at their sample offsets, and MIDI
    for (const AURenderEvent* event = eventListHead; event != nullptr; event = event->head.next)
    {
      handleEvent(event, timestamp);
    }

    // Get host channel counts
    const auto inputChannels = inputBufferList ? inputBufferList->mNumberBuffers : 0u;
    const auto outputChannels = outputBufferList ? outputBufferList->mNumberBuffers : 0u;
    const auto usableInputCh = std::min(inputChannels, static_cast<UInt32>(mInputChannelPointers.size()));
    const auto usableOutputCh = std::min(outputChannels, static_cast<UInt32>(mOutputChannelPointers.size()));

    // Hand the host transport (tempo, play state, song position) to the plugin
    if constexpr (receivesTransport<PluginType>())
    {
      mAutomation.setTransport(makeTransportInfo());
    }

    // Create buffer views and process
    if (!mBypassed)
    {
      if constexpr (std::is_same_v<Sample, float>)
      {
        // Float plugin — zero-copy path
        for (UInt32 ch = 0; ch < usableInputCh; ++ch)
          mInputChannelPointers[ch] = static_cast<const float*>(inputBufferList->mBuffers[ch].mData);

        for (UInt32 ch = 0; ch < usableOutputCh; ++ch)
          mOutputChannelPointers[ch] = static_cast<float*>(outputBufferList->mBuffers[ch].mData);

        auto inputView = choc::buffer::createChannelArrayView(
          mInputChannelPointers.data(),
          static_cast<choc::buffer::ChannelCount>(usableInputCh),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        auto outputView = choc::buffer::createChannelArrayView(
          mOutputChannelPointers.data(),
          static_cast<choc::buffer::ChannelCount>(usableOutputCh),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        mAutomation.process(inputView, outputView, MidiEventsView{mMidiEvents});
      }
      else
      {
        // Double plugin — convert float→double, process, convert double→float
        const auto frames = static_cast<std::size_t>(frameCount);

        mConvInputBuffer.resize(usableInputCh * frames);
        mConvOutputBuffer.resize(usableOutputCh * frames);
        mConvInputPointers.resize(usableInputCh);
        mConvOutputPointers.resize(usableOutputCh);

        for (UInt32 ch = 0; ch < usableInputCh; ++ch)
        {
          auto* dst = mConvInputBuffer.data() + ch * frames;
          mConvInputPointers[ch] = dst;
          const auto* src = static_cast<const float*>(inputBufferList->mBuffers[ch].mData);
          for (std::size_t i = 0; i < frames; ++i)
            dst[i] = static_cast<double>(src[i]);
        }

        for (UInt32 ch = 0; ch < usableOutputCh; ++ch)
        {
          auto* dst = mConvOutputBuffer.data() + ch * frames;
          mConvOutputPointers[ch] = dst;
          std::fill_n(dst, frames, 0.0);
        }

        auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const double* const*>(mConvInputPointers.data()),
          static_cast<choc::buffer::ChannelCount>(usableInputCh),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        auto outputView = choc::buffer::createChannelArrayView(
          mConvOutputPointers.data(),
          static_cast<choc::buffer::ChannelCount>(usableOutputCh),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        mAutomation.process(inputView, outputView, MidiEventsView{mMidiEvents});

        // Convert double output back to float
        for (UInt32 ch = 0; ch < usableOutputCh; ++ch)
        {
          const auto* src = mConvOutputBuffer.data() + ch * frames;
          auto* out = static_cast<float*>(outputBufferList->mBuffers[ch].mData);
          for (std::size_t i = 0; i < frames; ++i)
            out[i] = static_cast<float>(src[i]);
        }
      }

      // Send the plugin's generated MIDI to the host
      sendMidiOutput(timestamp, frameCount);
    }
    else
    {
      // Parameters still follow the host while bypassed
      mAutomation.applyPendingEvents();

      // Bypass: copy input to output or zero
      const auto channelsToCopy = std::min(inputChannels, outputChannels);
      for (UInt32 ch = 0; ch < channelsToCopy; ++ch)
      {
        if (inputBufferList->mBuffers[ch].mData != outputBufferList->mBuffers[ch].mData)
        {
          std::memcpy(outputBufferList->mBuffers[ch].mData,
                      inputBufferList->mBuffers[ch].mData,
                      frameCount * sizeof(float));
        }
      }
      for (UInt32 ch = channelsToCopy; ch < outputChannels; ++ch)
      {
        std::memset(outputBufferList->mBuffers[ch].mData, 0, frameCount * sizeof(float));
      }
    }
  }

  // Parameter access
  AUValue getParameter(AUParameterAddress address) const
  {
    const auto paramIndex = static_cast<std::size_t>(address);
    if (paramIndex >= PluginType::parameterCount())
    {
      return 0.0f;
    }
    return static_cast<AUValue>(mPlugin.getParameterValue(paramIndex));
  }

  void setParameter(AUParameterAddress address, AUValue value)
  {
    const auto paramIndex = static_cast<std::size_t>(address);
    if (paramIndex < PluginType::parameterCount())
    {
      mPlugin.setParameterValue(paramIndex, static_cast<double>(value));
    }
  }

  // State serialization
  NSData* serializeState() const
  {
    auto blob = mplug::serializeState(mPlugin);
    return [NSData dataWithBytes:blob.data() length:static_cast<NSUInteger>(blob.size())];
  }

  void deserializeState(NSData* stateData)
  {
    if (!stateData || [stateData length] == 0)
    {
      return;
    }

    mplug::deserializeState(mPlugin,
      static_cast<const uint8_t*>([stateData bytes]),
      static_cast<std::size_t>([stateData length]));
  }

  // Bypass
  void setBypassed(bool bypassed) { mBypassed = bypassed; }
  bool isBypassed() const { return mBypassed; }

  // Plugin access
  PluginType& plugin() { return mPlugin; }
  const PluginType& plugin() const { return mPlugin; }

  // Static metadata
  static constexpr std::string_view pluginName() { return PluginType::name(); }
  static constexpr std::size_t inputBusCount() { return PluginType::inputBusCount(); }
  static constexpr std::size_t outputBusCount() { return PluginType::outputBusCount(); }
  static constexpr int inputChannels() { return totalInputChannels<PluginType>(); }
  static constexpr int outputChannels() { return totalOutputChannels<PluginType>(); }
  static constexpr std::size_t paramCount() { return PluginType::parameterCount(); }

  double sampleRate() const { return mSampleRate; }
  double tailSeconds() const noexcept { return mplug::tailSeconds(mPlugin); }
  AUAudioFrameCount maxFrames() const { return mMaxFrames; }

  // The host's MIDI output block, captured by the audio unit in
  // allocateRenderResources (and cleared with nil on deallocate) so the render
  // thread never touches Objective-C properties.
  void setMidiOutputEventBlock(AUMIDIOutputEventBlock midiOutputEventBlock) { mMidiOutputEventBlock = midiOutputEventBlock; }

private:
  // Query the host blocks and convert the result to mplug's format-neutral
  // TransportInfo. Each field is only filled in when the host supplied the
  // block and it succeeded. Called from the render thread.
  TransportInfo makeTransportInfo() const
  {
    TransportInfo info;

    if (mMusicalContextBlock)
    {
      double currentTempo = 0.0;
      double timeSignatureNumerator = 0.0;
      NSInteger timeSignatureDenominator = 0;
      double currentBeatPosition = 0.0;
      NSInteger sampleOffsetToNextBeat = 0;
      double currentMeasureDownbeatPosition = 0.0;

      if (mMusicalContextBlock(&currentTempo, &timeSignatureNumerator, &timeSignatureDenominator, &currentBeatPosition,
                               &sampleOffsetToNextBeat, &currentMeasureDownbeatPosition))
      {
        info.tempo = currentTempo;
        info.timeSignature = TimeSignature{static_cast<int>(timeSignatureNumerator), static_cast<int>(timeSignatureDenominator)};
        info.positionBeats = currentBeatPosition;
        info.barStartBeats = currentMeasureDownbeatPosition;
      }
    }

    if (mTransportStateBlock)
    {
      AUHostTransportStateFlags flags = 0;
      double currentSamplePosition = 0.0;
      double cycleStartBeatPosition = 0.0;
      double cycleEndBeatPosition = 0.0;

      if (mTransportStateBlock(&flags, &currentSamplePosition, &cycleStartBeatPosition, &cycleEndBeatPosition))
      {
        info.isPlaying = (flags & AUHostTransportStateMoving) != 0;
        info.isRecording = (flags & AUHostTransportStateRecording) != 0;
        info.isLooping = (flags & AUHostTransportStateCycling) != 0;
        info.positionSamples = static_cast<int64_t>(currentSamplePosition);
        if (mSampleRate > 0.0)
        {
          info.positionSeconds = currentSamplePosition / mSampleRate;
        }
        info.loopStartBeats = cycleStartBeatPosition;
        info.loopEndBeats = cycleEndBeatPosition;
      }
    }

    return info;
  }

  void handleEvent(const AURenderEvent* event, const AudioTimeStamp* timestamp)
  {
    switch (event->head.eventType)
    {
      case AURenderEventParameter:
      case AURenderEventParameterRamp:
        handleParameterEvent(&event->parameter, timestamp);
        break;

      case AURenderEventMIDI:
        if constexpr (processesMidi<PluginType>())
        {
          handleMidiEvent(&event->MIDI, timestamp);
        }
        break;

      case AURenderEventMIDISysEx:
        // SysEx not currently supported
        break;

      default:
        break;
    }
  }

  // Queue a parameter change (or ramp) at its offset into this render cycle.
  // As for MIDI, the offset is the event's distance from the cycle's timestamp;
  // an event before the cycle (including an untranslated "immediate" one)
  // applies at its start, and one after it at its end.
  void handleParameterEvent(const AUParameterEvent* event, const AudioTimeStamp* timestamp)
  {
    const auto paramIndex = static_cast<std::size_t>(event->parameterAddress);
    if (paramIndex < PluginType::parameterCount())
    {
      const auto offset = event->eventSampleTime - static_cast<AUEventSampleTime>(timestamp->mSampleTime);
      const auto lastFrame = mCurrentFrameCount > 0 ? static_cast<AUEventSampleTime>(mCurrentFrameCount - 1) : AUEventSampleTime{0};
      mAutomation.addEvent(static_cast<uint32_t>(std::clamp<AUEventSampleTime>(offset, 0, lastFrame)), paramIndex,
                           static_cast<double>(event->value), event->rampDurationSampleFrames);
    }
  }

  void handleMidiEvent(const AUMIDIEvent* event, const AudioTimeStamp* timestamp)
  {
    if constexpr (processesMidi<PluginType>())
    {
      if (event->length == 0 || mMidiEvents.size() >= mMidiEvents.capacity())
      {
        return;
      }

      // Extract MIDI data
      const auto status = event->data[0];
      const auto data1 = event->length > 1 ? event->data[1] : uint8_t{0};
      const auto data2 = event->length > 2 ? event->data[2] : uint8_t{0};

      // Events carry an absolute sample time, so the offset into this render
      // cycle is its distance from the cycle's timestamp. Sample times can be
      // negative, so the sign says nothing about the event. An event outside
      // the cycle (including an untranslated "immediate" one) is clamped into it.
      const auto offset = event->eventSampleTime - static_cast<AUEventSampleTime>(timestamp->mSampleTime);
      const auto lastFrame = mCurrentFrameCount > 0 ? static_cast<AUEventSampleTime>(mCurrentFrameCount - 1) : AUEventSampleTime{0};

      // Queue the event for process(). Messages MidiEvent cannot represent are dropped.
      if (const auto midiEvent = MidiEvent::fromBytes(status, data1, data2, static_cast<int32_t>(std::clamp<AUEventSampleTime>(offset, 0, lastFrame))))
      {
        mMidiEvents.push_back(*midiEvent);
      }
    }
  }

  // Send the events generated by the last process() call to the host's MIDI
  // output block, timestamped at their sample offset within this render cycle.
  void sendMidiOutput(const AudioTimeStamp* timestamp, AUAudioFrameCount frameCount)
  {
    if constexpr (generatesMidi<PluginType>())
    {
      if (!mMidiOutputEventBlock)
        return;

      const auto blockStart = static_cast<AUEventSampleTime>(timestamp->mSampleTime);

      for (const auto& event : mAutomation.midiOutput())
      {
        const auto bytes = toMidiBytes(event);
        if (bytes.size == 0)
          continue;

        const auto offset = static_cast<AUEventSampleTime>(clampSampleOffset(event.sampleOffset, frameCount));
        mMidiOutputEventBlock(blockStart + offset, 0, bytes.size, bytes.data.data());
      }
    }
  }

  PluginType mPlugin;
  AutomationProcessor<PluginType> mAutomation{mPlugin};  // Applies parameter changes at their sample offsets
  double mSampleRate = 44100.0;
  AUAudioFrameCount mMaxFrames = 1024;
  bool mBypassed = false;

  AUHostMusicalContextBlock mMusicalContextBlock = nil;
  AUHostTransportStateBlock mTransportStateBlock = nil;

  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;

  // MIDI events for the current block, collected from the render event list
  static constexpr std::size_t kMaxMidiEventsPerBlock = 1024;
  std::vector<MidiEvent> mMidiEvents;
  AUAudioFrameCount mCurrentFrameCount = 0;

  // Conversion buffers for double plugins (AUv3 host provides float only)
  std::vector<Sample> mConvInputBuffer;
  std::vector<Sample> mConvOutputBuffer;
  std::vector<const Sample*> mConvInputPointers;
  std::vector<Sample*> mConvOutputPointers;

  AUMIDIOutputEventBlock mMidiOutputEventBlock = nil;
};

} // namespace mplug::auv3
