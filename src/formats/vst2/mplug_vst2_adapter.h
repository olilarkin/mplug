#pragma once

#include <mplug/mplug_editor_host.h>
#include <mplug/mplug_midi.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>

#include "aeffectx.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

namespace mplug::vst2
{

// Opcode for sending events (MIDI output) to the host. Named numerically for
// the same reason as the gesture opcodes below.
inline constexpr VstInt32 kAudioMasterProcessEvents = 8;

// Host-gesture opcodes (VST 2.4). Some stripped SDK copies omit the named
// enumerators, so use the canonical numeric values. audioMasterAutomate (0) is
// always present.
inline constexpr VstInt32 kAudioMasterBeginEdit = 43;
inline constexpr VstInt32 kAudioMasterEndEdit = 44;

// Host time-info opcode (VST 2.x), for the same reason.
inline constexpr VstInt32 kAudioMasterGetTime = 7;

template<Plugin PluginType>
class Vst2Adapter : public mplug::EditorHost
{
  using Sample = SampleTypeOf<PluginType>;

public:
  Vst2Adapter(audioMasterCallback hostCallback, VstInt32 uniqueID)
    : mHostCallback(hostCallback)
  {
    MPLUG_RTSAN_INIT();

    // Pre-size the host->UI parameter queue so the audio thread never allocates.
    mEditorParamFifo.reset(mplug::kEditorParameterQueueCapacity);

    std::memset(&mAEffect, 0, sizeof(AEffect));
    mAEffect.magic = kEffectMagic;
    mAEffect.dispatcher = dispatcherCallback;
    mAEffect.setParameter = setParameterCallback;
    mAEffect.getParameter = getParameterCallback;
    mAEffect.processReplacing = processReplacingCallback;
    mAEffect.numPrograms = 1;
    mAEffect.numParams = static_cast<VstInt32>(PluginType::parameterCount());
    mAEffect.numInputs = static_cast<VstInt32>(totalInputChannels<PluginType>());
    mAEffect.numOutputs = static_cast<VstInt32>(totalOutputChannels<PluginType>());
    mAEffect.uniqueID = uniqueID;
    mAEffect.version = 1;
    mAEffect.object = this;

    mAEffect.flags = effFlagsCanReplacing | effFlagsProgramChunks;
    mAEffect.initialDelay = static_cast<VstInt32>(latency<PluginType>());

    if constexpr (std::is_same_v<Sample, double>)
    {
      mAEffect.flags |= effFlagsCanDoubleReplacing;
      mAEffect.processDoubleReplacing = processDoubleReplacingCallback;
    }

    if constexpr (processesMidi<PluginType>())
    {
      mAEffect.flags |= effFlagsIsSynth;
    }

    if constexpr (hasEditor<PluginType>())
    {
      mAEffect.flags |= effFlagsHasEditor;
      auto editorSize = defaultEditorSize<PluginType>();
      mEditorRect.left = 0;
      mEditorRect.top = 0;
      mEditorRect.right = static_cast<VstInt16>(editorSize.width);
      mEditorRect.bottom = static_cast<VstInt16>(editorSize.height);
    }

    // Pre-allocate channel pointer vectors
    mInputChannelPointers.resize(static_cast<std::size_t>(totalInputChannels<PluginType>()));
    mOutputChannelPointers.resize(static_cast<std::size_t>(totalOutputChannels<PluginType>()));

    // Pre-allocate the MIDI output event list so the audio thread never allocates
    if constexpr (generatesMidi<PluginType>())
    {
      mOutputMidiEvents.resize(kMaxMidiOutputEvents);

      // VstEvents ends in a variable-length pointer array, declared with 2 slots
      const auto listBytes = sizeof(VstEvents) + (kMaxMidiOutputEvents - 2) * sizeof(VstEvent*);
      mOutputEventListStorage.resize((listBytes + sizeof(VstIntPtr) - 1) / sizeof(VstIntPtr));
    }
  }

  ~Vst2Adapter() = default;

  AEffect* getAEffect() { return &mAEffect; }

  PluginType& getPlugin() { return mPlugin; }

  mplug::EditorHost* getEditorHost() { return this; }

  //--- mplug::EditorHost (called on the UI/message thread) ---
  void beginParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount() && mHostCallback)
      mHostCallback(&mAEffect, kAudioMasterBeginEdit, static_cast<VstInt32>(index), 0, nullptr, 0.0f);
  }

  void performParameterEdit(std::size_t index, double plainValue) override
  {
    if (index >= PluginType::parameterCount())
      return;

    mPlugin.setParameterValue(index, plainValue);  // DSP follows immediately
    if (mHostCallback)
    {
      const float normalized = normalizeParameterValue(index, plainValue);
      mHostCallback(&mAEffect, audioMasterAutomate, static_cast<VstInt32>(index), 0, nullptr, normalized);
    }
  }

  void endParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount() && mHostCallback)
      mHostCallback(&mAEffect, kAudioMasterEndEdit, static_cast<VstInt32>(index), 0, nullptr, 0.0f);
  }

  bool popParameterChange(mplug::ParameterChange& out) override
  {
    return mEditorParamFifo.pop(out);
  }

  bool consumeFullRefresh() override { return mEditorNeedsFullRefresh.exchange(false); }

private:
  static Vst2Adapter* fromEffect(AEffect* effect)
  {
    return static_cast<Vst2Adapter*>(effect->object);
  }

  // --- Normalisation helpers ---

  static float normalizeParameterValue(std::size_t index, double plainValue)
  {
    const auto info = PluginType::parameterInfo(index);
    const auto range = info.maxValue - info.minValue;
    if (range == 0.0)
      return 0.0f;
    return static_cast<float>((plainValue - info.minValue) / range);
  }

  static double denormalizeParameterValue(std::size_t index, float normalized)
  {
    const auto info = PluginType::parameterInfo(index);
    return info.minValue + static_cast<double>(normalized) * (info.maxValue - info.minValue);
  }

  // --- Transport ---

  // Ask the host for its time info and hand it to the plugin. Called on the
  // audio thread at the start of each process callback. Real-time safe.
  void updateTransport() noexcept
  {
    if constexpr (receivesTransport<PluginType>())
    {
      TransportInfo info;

      const VstIntPtr requestMask = kVstTempoValid | kVstPpqPosValid | kVstBarsValid | kVstCyclePosValid | kVstTimeSigValid;
      const auto* timeInfo = mHostCallback
                               ? reinterpret_cast<const VstTimeInfo*>(mHostCallback(&mAEffect, kAudioMasterGetTime, 0, requestMask, nullptr, 0.0f))
                               : nullptr;

      if (timeInfo != nullptr)
      {
        const auto flags = timeInfo->flags;

        info.isPlaying = (flags & kVstTransportPlaying) != 0;
        info.isRecording = (flags & kVstTransportRecording) != 0;
        info.isLooping = (flags & kVstTransportCycleActive) != 0;

        // samplePos and sampleRate are always valid
        info.positionSamples = static_cast<int64_t>(timeInfo->samplePos);
        if (timeInfo->sampleRate > 0.0)
          info.positionSeconds = timeInfo->samplePos / timeInfo->sampleRate;

        if (flags & kVstTempoValid)
          info.tempo = timeInfo->tempo;

        if (flags & kVstTimeSigValid)
          info.timeSignature = TimeSignature{static_cast<int>(timeInfo->timeSigNumerator), static_cast<int>(timeInfo->timeSigDenominator)};

        if (flags & kVstPpqPosValid)
          info.positionBeats = timeInfo->ppqPos;

        if (flags & kVstBarsValid)
          info.barStartBeats = timeInfo->barStartPos;

        if (flags & kVstCyclePosValid)
        {
          info.loopStartBeats = timeInfo->cycleStartPos;
          info.loopEndBeats = timeInfo->cycleEndPos;
        }
      }

      mPlugin.setTransport(info);
    }
  }

  // --- Static callbacks ---

  static float VSTCALLBACK getParameterCallback(AEffect* effect, VstInt32 index)
  {
    auto* adapter = fromEffect(effect);
    if (index < 0 || static_cast<std::size_t>(index) >= PluginType::parameterCount())
      return 0.0f;
    double plainValue = adapter->mPlugin.getParameterValue(static_cast<std::size_t>(index));
    return normalizeParameterValue(static_cast<std::size_t>(index), plainValue);
  }

  static void VSTCALLBACK setParameterCallback(AEffect* effect, VstInt32 index, float value)
  {
    auto* adapter = fromEffect(effect);
    if (index < 0 || static_cast<std::size_t>(index) >= PluginType::parameterCount())
      return;
    double plainValue = denormalizeParameterValue(static_cast<std::size_t>(index), value);
    adapter->mPlugin.setParameterValue(static_cast<std::size_t>(index), plainValue);
    adapter->mEditorParamFifo.push({static_cast<std::size_t>(index), plainValue});  // host -> UI
  }

  static void VSTCALLBACK processReplacingCallback(AEffect* effect, float** inputs, float** outputs, VstInt32 sampleFrames)
  {
    auto* adapter = fromEffect(effect);
    MPLUG_RTSAN_SCOPED_REALTIME();

    adapter->updateTransport();

    const auto frameCount = static_cast<choc::buffer::FrameCount>(sampleFrames);
    const auto numInputChannels = static_cast<choc::buffer::ChannelCount>(totalInputChannels<PluginType>());
    const auto numOutputChannels = static_cast<choc::buffer::ChannelCount>(totalOutputChannels<PluginType>());

    if constexpr (std::is_same_v<Sample, float>)
    {
      // Direct: float plugin with float buffers
      for (std::size_t ch = 0; ch < numInputChannels; ++ch)
        adapter->mInputChannelPointers[ch] = inputs[ch];
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
        adapter->mOutputChannelPointers[ch] = outputs[ch];

      auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const float* const*>(adapter->mInputChannelPointers.data()),
        numInputChannels, frameCount);
      auto outputView = choc::buffer::createChannelArrayView(
        adapter->mOutputChannelPointers.data(),
        numOutputChannels, frameCount);

      if constexpr (hasMidiProcess<PluginType>())
        adapter->mPlugin.process(inputView, outputView, MidiEventsView{adapter->mMidiEvents});
      else
        adapter->mPlugin.process(inputView, outputView);
    }
    else
    {
      // Double plugin receiving float buffers: convert
      adapter->ensureConversionBuffers(static_cast<std::size_t>(sampleFrames));

      // Convert float inputs to double
      for (std::size_t ch = 0; ch < numInputChannels; ++ch)
      {
        for (VstInt32 s = 0; s < sampleFrames; ++s)
          adapter->mDoubleInputBuffer[ch * static_cast<std::size_t>(sampleFrames) + static_cast<std::size_t>(s)] = static_cast<double>(inputs[ch][s]);
        adapter->mInputChannelPointers[ch] = &adapter->mDoubleInputBuffer[ch * static_cast<std::size_t>(sampleFrames)];
      }
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
        adapter->mOutputChannelPointers[ch] = &adapter->mDoubleOutputBuffer[ch * static_cast<std::size_t>(sampleFrames)];

      auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const double* const*>(adapter->mInputChannelPointers.data()),
        numInputChannels, frameCount);
      auto outputView = choc::buffer::createChannelArrayView(
        adapter->mOutputChannelPointers.data(),
        numOutputChannels, frameCount);

      if constexpr (hasMidiProcess<PluginType>())
        adapter->mPlugin.process(inputView, outputView, MidiEventsView{adapter->mMidiEvents});
      else
        adapter->mPlugin.process(inputView, outputView);

      // Convert double outputs back to float
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
        for (VstInt32 s = 0; s < sampleFrames; ++s)
          outputs[ch][s] = static_cast<float>(adapter->mDoubleOutputBuffer[ch * static_cast<std::size_t>(sampleFrames) + static_cast<std::size_t>(s)]);
    }

    adapter->sendMidiOutput(sampleFrames);
    adapter->mMidiEvents.clear();
  }

  static void VSTCALLBACK processDoubleReplacingCallback(AEffect* effect, double** inputs, double** outputs, VstInt32 sampleFrames)
  {
    if constexpr (std::is_same_v<Sample, double>)
    {
      auto* adapter = fromEffect(effect);
      MPLUG_RTSAN_SCOPED_REALTIME();

      adapter->updateTransport();

      const auto frameCount = static_cast<choc::buffer::FrameCount>(sampleFrames);
      const auto numInputChannels = static_cast<choc::buffer::ChannelCount>(totalInputChannels<PluginType>());
      const auto numOutputChannels = static_cast<choc::buffer::ChannelCount>(totalOutputChannels<PluginType>());

      for (std::size_t ch = 0; ch < numInputChannels; ++ch)
        adapter->mInputChannelPointers[ch] = inputs[ch];
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
        adapter->mOutputChannelPointers[ch] = outputs[ch];

      auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const double* const*>(adapter->mInputChannelPointers.data()),
        numInputChannels, frameCount);
      auto outputView = choc::buffer::createChannelArrayView(
        adapter->mOutputChannelPointers.data(),
        numOutputChannels, frameCount);

      if constexpr (hasMidiProcess<PluginType>())
        adapter->mPlugin.process(inputView, outputView, MidiEventsView{adapter->mMidiEvents});
      else
        adapter->mPlugin.process(inputView, outputView);

      adapter->sendMidiOutput(sampleFrames);
      adapter->mMidiEvents.clear();
    }
  }

  // Send the plugin's generated MIDI to the host. Called on the audio thread
  // straight after process(). Events beyond kMaxMidiOutputEvents are dropped.
  void sendMidiOutput(VstInt32 sampleFrames) noexcept
  {
    if constexpr (generatesMidi<PluginType>())
    {
      const auto events = mPlugin.midiOutput();
      if (events.empty() || !mHostCallback)
        return;

      const auto frameCount = static_cast<uint32_t>(std::max<VstInt32>(sampleFrames, 0));
      auto* list = reinterpret_cast<VstEvents*>(mOutputEventListStorage.data());
      std::size_t count = 0;

      for (const auto& event : events)
      {
        if (count == kMaxMidiOutputEvents)
          break;

        const auto bytes = toMidiBytes(event);
        if (bytes.size == 0)
          continue;

        auto& midiEvent = mOutputMidiEvents[count];
        midiEvent = {};
        midiEvent.type = kVstMidiType;
        midiEvent.byteSize = sizeof(VstMidiEvent);
        midiEvent.deltaFrames = static_cast<VstInt32>(clampSampleOffset(event.sampleOffset, frameCount));
        for (std::size_t i = 0; i < bytes.size; ++i)
          midiEvent.midiData[i] = static_cast<char>(bytes.data[i]);

        list->events[count] = reinterpret_cast<VstEvent*>(&midiEvent);
        ++count;
      }

      if (count == 0)
        return;

      list->numEvents = static_cast<VstInt32>(count);
      list->reserved = 0;
      mHostCallback(&mAEffect, kAudioMasterProcessEvents, 0, 0, list, 0.0f);
    }
  }

  void ensureConversionBuffers(std::size_t frameCount)
  {
    if constexpr (!std::is_same_v<Sample, float>)
    {
      const auto inputSize = static_cast<std::size_t>(totalInputChannels<PluginType>()) * frameCount;
      const auto outputSize = static_cast<std::size_t>(totalOutputChannels<PluginType>()) * frameCount;
      if (mDoubleInputBuffer.size() < inputSize)
        mDoubleInputBuffer.resize(inputSize);
      if (mDoubleOutputBuffer.size() < outputSize)
        mDoubleOutputBuffer.resize(outputSize);
    }
  }

  // --- MIDI event processing ---

  void processVstEvents(VstEvents* events)
  {
    if constexpr (processesMidi<PluginType>())
    {
      for (VstInt32 i = 0; i < events->numEvents; ++i)
      {
        auto* event = events->events[i];
        if (event->type == kVstMidiType)
        {
          auto* midiEvent = reinterpret_cast<VstMidiEvent*>(event);
          auto status = static_cast<uint8_t>(midiEvent->midiData[0] & 0xF0);
          auto channel = static_cast<uint8_t>(midiEvent->midiData[0] & 0x0F);
          auto data1 = static_cast<uint8_t>(midiEvent->midiData[1]);
          auto data2 = static_cast<uint8_t>(midiEvent->midiData[2]);
          auto offset = static_cast<int32_t>(midiEvent->deltaFrames);

          if (status == 0x90 && data2 > 0)
          {
            mMidiEvents.push_back(MidiEvent::noteOn(channel, data1, data2 / 127.0f, offset));
          }
          else if (status == 0x80 || (status == 0x90 && data2 == 0))
          {
            mMidiEvents.push_back(MidiEvent::noteOff(channel, data1, data2 / 127.0f, offset));
          }
          else if (status == 0xB0)
          {
            mMidiEvents.push_back(MidiEvent::controlChange(channel, data1, data2 / 127.0f, offset));
          }
          else if (status == 0xE0)
          {
            int pitchBend = (data2 << 7) | data1;
            float normalized = (pitchBend - 8192) / 8192.0f;
            mMidiEvents.push_back(MidiEvent::pitchBendEvent(channel, normalized, offset));
          }
          else if (status == 0xA0)
          {
            // Polyphonic aftertouch
            MidiEvent e;
            e.type = MidiEvent::Type::Aftertouch;
            e.sampleOffset = offset;
            e.aftertouch.channel = channel;
            e.aftertouch.note = data1;
            e.aftertouch.pressure = data2 / 127.0f;
            mMidiEvents.push_back(e);
          }
          else if (status == 0xD0)
          {
            // Channel pressure
            MidiEvent e;
            e.type = MidiEvent::Type::ChannelPressure;
            e.sampleOffset = offset;
            e.channelPressure.channel = channel;
            e.channelPressure.pressure = data1 / 127.0f;
            mMidiEvents.push_back(e);
          }
        }
      }
    }
  }

  // --- Dispatcher ---

  static VstIntPtr VSTCALLBACK dispatcherCallback(AEffect* effect, VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt)
  {
    // effClose can arrive before object is set (if host calls close on a failed init)
    if (opcode == effClose)
    {
      auto* adapter = fromEffect(effect);
      delete adapter;
      return 0;
    }

    auto* adapter = fromEffect(effect);
    if (!adapter)
      return 0;

    return adapter->handleDispatch(opcode, index, value, ptr, opt);
  }

  VstIntPtr handleDispatch(VstInt32 opcode, VstInt32 index, VstIntPtr value, void* ptr, float opt)
  {
    (void)opt;

    switch (opcode)
    {
      case effOpen:
        return 0;

      case effSetSampleRate:
        mSampleRate = static_cast<double>(opt);
        return 0;

      case effSetBlockSize:
        mBlockSize = static_cast<int>(value);
        return 0;

      case effMainsChanged:
      {
        if (value)
        {
          mPlugin.prepare(mSampleRate, mBlockSize);
        }
        else
        {
          mPlugin.reset();
        }
        return 0;
      }

      case effGetParamLabel:
      {
        if (index >= 0 && static_cast<std::size_t>(index) < PluginType::parameterCount())
        {
          const auto info = PluginType::parameterInfo(static_cast<std::size_t>(index));
          const char* label = "";
          switch (info.unit)
          {
            case ParameterUnit::Decibels: label = "dB"; break;
            case ParameterUnit::Percent: label = "%"; break;
            case ParameterUnit::Hertz: label = "Hz"; break;
            case ParameterUnit::Milliseconds: label = "ms"; break;
            case ParameterUnit::Seconds: label = "s"; break;
            case ParameterUnit::Samples: label = "smp"; break;
            case ParameterUnit::Semitones: label = "st"; break;
            case ParameterUnit::Cents: label = "ct"; break;
            case ParameterUnit::Octaves: label = "oct"; break;
            case ParameterUnit::Pan: label = ""; break;
            case ParameterUnit::Ratio: label = ":1"; break;
            default: break;
          }
          vst_strncpy(static_cast<char*>(ptr), label, kVstMaxParamStrLen);
        }
        return 0;
      }

      case effGetParamDisplay:
      {
        if (index >= 0 && static_cast<std::size_t>(index) < PluginType::parameterCount())
        {
          const auto paramIdx = static_cast<std::size_t>(index);
          const auto info = PluginType::parameterInfo(paramIdx);
          double plainValue = mPlugin.getParameterValue(paramIdx);

          // Use value strings if available
          if (info.hasValueStrings())
          {
            auto valueStr = info.getValueString(plainValue);
            if (!valueStr.empty())
            {
              auto len = std::min(valueStr.size(), static_cast<std::size_t>(kVstMaxParamStrLen));
              std::memcpy(ptr, valueStr.data(), len);
              static_cast<char*>(ptr)[len] = '\0';
              return 0;
            }
          }

          char buf[kVstMaxParamStrLen + 1];
          if (info.isStepped())
            std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(plainValue));
          else
            std::snprintf(buf, sizeof(buf), "%.2f", plainValue);
          vst_strncpy(static_cast<char*>(ptr), buf, kVstMaxParamStrLen);
        }
        return 0;
      }

      case effGetParamName:
      {
        if (index >= 0 && static_cast<std::size_t>(index) < PluginType::parameterCount())
        {
          const auto info = PluginType::parameterInfo(static_cast<std::size_t>(index));
          auto len = std::min(info.name.size(), static_cast<std::size_t>(kVstMaxParamStrLen));
          std::memcpy(ptr, info.name.data(), len);
          static_cast<char*>(ptr)[len] = '\0';
        }
        return 0;
      }

      case effGetChunk:
      {
        // index: 0 = bank, 1 = program (we treat both the same)
        mStateData = serializeState(mPlugin);
        *static_cast<void**>(ptr) = mStateData.data();
        return static_cast<VstIntPtr>(mStateData.size());
      }

      case effSetChunk:
      {
        // value = byte size, ptr = data
        deserializeState(mPlugin, static_cast<const uint8_t*>(ptr), static_cast<std::size_t>(value));
        mEditorNeedsFullRefresh.store(true);  // editor re-reads all params
        return 0;
      }

      case effProcessEvents:
      {
        processVstEvents(static_cast<VstEvents*>(ptr));
        return 1;
      }

      case effGetEffectName:
      {
        auto name = PluginType::name();
        auto len = std::min(name.size(), static_cast<std::size_t>(kVstMaxEffectNameLen));
        std::memcpy(ptr, name.data(), len);
        static_cast<char*>(ptr)[len] = '\0';
        return 1;
      }

      case effGetVendorString:
      {
        vst_strncpy(static_cast<char*>(ptr), mVendorName.c_str(), kVstMaxVendorStrLen);
        return 1;
      }

      case effGetProductString:
      {
        auto name = PluginType::name();
        auto len = std::min(name.size(), static_cast<std::size_t>(kVstMaxProductStrLen));
        std::memcpy(ptr, name.data(), len);
        static_cast<char*>(ptr)[len] = '\0';
        return 1;
      }

      case effGetVendorVersion:
        return mVersion;

      case effGetPlugCategory:
      {
        if constexpr (processesMidi<PluginType>())
          return kPlugCategSynth;
        else
          return kPlugCategEffect;
      }

      case effCanDo:
      {
        const char* canDoStr = static_cast<const char*>(ptr);

        if (std::strcmp(canDoStr, "receiveVstEvents") == 0 ||
            std::strcmp(canDoStr, "receiveVstMidiEvent") == 0)
        {
          if constexpr (processesMidi<PluginType>())
            return 1;
          else
            return -1;
        }

        if (std::strcmp(canDoStr, "sendVstEvents") == 0 ||
            std::strcmp(canDoStr, "sendVstMidiEvent") == 0)
        {
          if constexpr (generatesMidi<PluginType>())
            return 1;
          else
            return -1;
        }

        return 0; // don't know
      }

      case effGetVstVersion:
        return kVstVersion;

      case effCanBeAutomated:
      {
        if (index >= 0 && static_cast<std::size_t>(index) < PluginType::parameterCount())
        {
          const auto info = PluginType::parameterInfo(static_cast<std::size_t>(index));
          return info.isAutomatable() ? 1 : 0;
        }
        return 0;
      }

      case effGetInputProperties:
      {
        if (ptr)
        {
          auto* pinProps = static_cast<VstPinProperties*>(ptr);
          std::memset(pinProps, 0, sizeof(VstPinProperties));

          // Map flat channel index to bus info
          int channelIdx = index;
          for (std::size_t bus = 0; bus < PluginType::inputBusCount(); ++bus)
          {
            auto busInfo = PluginType::inputBusInfo(bus);
            if (channelIdx < busInfo.channelCount)
            {
              auto len = std::min(busInfo.name.size(), static_cast<std::size_t>(kVstMaxLabelLen - 1));
              std::memcpy(pinProps->label, busInfo.name.data(), len);
              pinProps->label[len] = '\0';
              pinProps->flags = kVstPinIsActive;
              if (busInfo.channelCount == 2 && (channelIdx % 2) == 0)
                pinProps->flags |= kVstPinIsStereo;
              return 1;
            }
            channelIdx -= busInfo.channelCount;
          }
        }
        return 0;
      }

      case effGetOutputProperties:
      {
        if (ptr)
        {
          auto* pinProps = static_cast<VstPinProperties*>(ptr);
          std::memset(pinProps, 0, sizeof(VstPinProperties));

          int channelIdx = index;
          for (std::size_t bus = 0; bus < PluginType::outputBusCount(); ++bus)
          {
            auto busInfo = PluginType::outputBusInfo(bus);
            if (channelIdx < busInfo.channelCount)
            {
              auto len = std::min(busInfo.name.size(), static_cast<std::size_t>(kVstMaxLabelLen - 1));
              std::memcpy(pinProps->label, busInfo.name.data(), len);
              pinProps->label[len] = '\0';
              pinProps->flags = kVstPinIsActive;
              if (busInfo.channelCount == 2 && (channelIdx % 2) == 0)
                pinProps->flags |= kVstPinIsStereo;
              return 1;
            }
            channelIdx -= busInfo.channelCount;
          }
        }
        return 0;
      }

      case effGetParameterProperties:
      {
        if (index >= 0 && static_cast<std::size_t>(index) < PluginType::parameterCount() && ptr)
        {
          auto* props = static_cast<VstParameterProperties*>(ptr);
          std::memset(props, 0, sizeof(VstParameterProperties));

          const auto info = PluginType::parameterInfo(static_cast<std::size_t>(index));
          auto len = std::min(info.name.size(), static_cast<std::size_t>(kVstMaxLabelLen - 1));
          std::memcpy(props->label, info.name.data(), len);
          props->label[len] = '\0';

          if (info.isStepped())
          {
            props->flags |= kVstParameterUsesIntegerMinMax | kVstParameterUsesIntStep;
            props->minInteger = static_cast<VstInt32>(info.minValue);
            props->maxInteger = static_cast<VstInt32>(info.maxValue);
            props->stepInteger = 1;
            props->largeStepInteger = 1;
          }
          else
          {
            props->flags |= kVstParameterUsesFloatStep;
            auto range = static_cast<float>(info.maxValue - info.minValue);
            props->stepFloat = range / 100.0f;
            props->smallStepFloat = range / 1000.0f;
            props->largeStepFloat = range / 10.0f;
          }

          if (info.isAutomatable())
          {
            props->flags |= kVstParameterCanRamp;
          }

          return 1;
        }
        return 0;
      }

      case effGetTailSize:
        // VST2 convention: 0 = not reported (host default), 1 = no tail,
        // otherwise the tail length in samples.
        if constexpr (hasTail<PluginType>())
        {
          const auto samples = tailSamples(mPlugin, mSampleRate);
          if (samples == 0)
            return 1;
          return static_cast<VstIntPtr>(std::min(samples, static_cast<uint32_t>(std::numeric_limits<VstInt32>::max())));
        }
        return 0;

      case effGetProgram:
        return 0;

      case effSetProgram:
        return 0;

      case effGetProgramName:
      {
        auto name = PluginType::name();
        auto len = std::min(name.size(), static_cast<std::size_t>(kVstMaxProgNameLen));
        std::memcpy(ptr, name.data(), len);
        static_cast<char*>(ptr)[len] = '\0';
        return 0;
      }

      case effGetProgramNameIndexed:
      {
        if (index == 0)
        {
          auto name = PluginType::name();
          auto len = std::min(name.size(), static_cast<std::size_t>(kVstMaxProgNameLen));
          std::memcpy(ptr, name.data(), len);
          static_cast<char*>(ptr)[len] = '\0';
          return 1;
        }
        return 0;
      }

      case effEditGetRect:
      {
        if constexpr (hasEditor<PluginType>())
        {
          *static_cast<ERect**>(ptr) = &mEditorRect;
          return 1;
        }
        return 0;
      }

      case effEditOpen:
      {
        if constexpr (hasEditor<PluginType>())
        {
          // Hand the plugin its upward channel to the host before building the editor.
          if constexpr (requires(PluginType& p) { p.setEditorHost(static_cast<mplug::EditorHost*>(nullptr)); })
          {
            mPlugin.setEditorHost(getEditorHost());
          }
#if defined(__APPLE__)
          mPlugin.createEditor(ptr, WindowType::Cocoa);
#elif defined(_WIN32)
          mPlugin.createEditor(ptr, WindowType::Win32);
#elif defined(__linux__)
          mPlugin.createEditor(ptr, WindowType::X11);
#endif
          return 1;
        }
        return 0;
      }

      case effEditClose:
      {
        if constexpr (hasEditor<PluginType>())
        {
          mPlugin.destroyEditor();
          return 0;
        }
        return 0;
      }

      case effEditIdle:
        return 0;

      case effStartProcess:
      case effStopProcess:
        return 0;

      case effGetNumMidiInputChannels:
      {
        if constexpr (processesMidi<PluginType>())
          return 16;
        return 0;
      }

      case effGetNumMidiOutputChannels:
      {
        if constexpr (generatesMidi<PluginType>())
          return 16;
        return 0;
      }

      default:
        return 0;
    }
  }

public:
  // Called by the entry point macro to configure metadata
  void setVendorName(const char* name) { mVendorName = name; }
  void setVersion(VstInt32 version) { mVersion = version; }

private:
  AEffect mAEffect;
  audioMasterCallback mHostCallback;
  PluginType mPlugin;

  // host -> UI parameter sync (drained by the editor's UI-thread poll timer).
  // Producer is setParameter (host automation); effSetChunk sets the refresh flag.
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::ParameterChange> mEditorParamFifo;
  std::atomic<bool> mEditorNeedsFullRefresh{false};

  double mSampleRate = 44100.0;
  int mBlockSize = 1024;

  std::string mVendorName = "MPlug";
  VstInt32 mVersion = 1;

  // State serialization buffer (must persist between getChunk calls)
  std::vector<uint8_t> mStateData;

  // MIDI events for current block
  std::vector<MidiEvent> mMidiEvents;

  // MIDI output: event storage plus the VstEvents list handed to the host
  static constexpr std::size_t kMaxMidiOutputEvents = 1024;
  std::vector<VstMidiEvent> mOutputMidiEvents;
  std::vector<VstIntPtr> mOutputEventListStorage;

  // Channel pointer arrays for building choc buffer views
  std::vector<const Sample*> mInputChannelPointers;
  std::vector<Sample*> mOutputChannelPointers;

  // Conversion buffers for double plugins receiving float host buffers
  std::vector<double> mDoubleInputBuffer;
  std::vector<double> mDoubleOutputBuffer;

  // Editor
  ERect mEditorRect{};
};

} // namespace mplug::vst2
