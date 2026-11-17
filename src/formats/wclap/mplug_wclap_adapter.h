#pragma once

// Minimal CLAP adapter for WCLAP (WebAssembly) builds
// No clap-helpers dependency, no GUI code

#include <mplug/mplug_plugin.h>
#include <mplug/mplug_state.h>

#include <clap/clap.h>

#include "../clap/mplug_clap_midi.h"
#include "../clap/mplug_clap_transport.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <vector>

namespace mplug::wclap
{

template<Plugin PluginType>
class WClapAdapter
{
  using Sample = SampleTypeOf<PluginType>;

public:
  WClapAdapter(const clap_plugin_descriptor* descriptor, const clap_host* host)
    : mDescriptor(descriptor)
    , mHost(host)
  {
    // Initialize clap_plugin struct with function pointers
    mClapPlugin.desc = descriptor;
    mClapPlugin.plugin_data = this;
    mClapPlugin.init = pluginInit;
    mClapPlugin.destroy = pluginDestroy;
    mClapPlugin.activate = pluginActivate;
    mClapPlugin.deactivate = pluginDeactivate;
    mClapPlugin.start_processing = pluginStartProcessing;
    mClapPlugin.stop_processing = pluginStopProcessing;
    mClapPlugin.reset = pluginReset;
    mClapPlugin.process = pluginProcess;
    mClapPlugin.get_extension = pluginGetExtension;
    mClapPlugin.on_main_thread = pluginOnMainThread;

    // Pre-allocate channel pointer arrays
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);
  }

  const clap_plugin* clapPlugin() const
  {
    return &mClapPlugin;
  }

private:
  // Static callbacks that forward to instance methods
  static bool pluginInit(const clap_plugin* plugin)
  {
    return true;
  }

  static void pluginDestroy(const clap_plugin* plugin)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    delete self;
  }

  static bool pluginActivate(const clap_plugin* plugin, double sampleRate, uint32_t minFrameCount, uint32_t maxFrameCount)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    return self->activate(sampleRate, minFrameCount, maxFrameCount);
  }

  static void pluginDeactivate(const clap_plugin* plugin)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    self->deactivate();
  }

  static bool pluginStartProcessing(const clap_plugin* plugin)
  {
    return true;
  }

  static void pluginStopProcessing(const clap_plugin* plugin)
  {
  }

  static void pluginReset(const clap_plugin* plugin)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    self->mPlugin.reset();
  }

  static clap_process_status pluginProcess(const clap_plugin* plugin, const clap_process* process)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    return self->process(process);
  }

  static const void* pluginGetExtension(const clap_plugin* plugin, const char* id)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    return self->getExtension(id);
  }

  static void pluginOnMainThread(const clap_plugin* plugin)
  {
  }

  // Instance methods
  bool activate(double sampleRate, uint32_t minFrameCount, uint32_t maxFrameCount)
  {
    mSampleRate = sampleRate;
    mMaxFrameCount = maxFrameCount;

    // Ask the host (main thread) which note dialect it takes, for MIDI output
    if constexpr (generatesMidi<PluginType>())
    {
      mSendNotesAsMidi = mplug::clap::hostNeedsNotesAsMidi(mHost);
    }

    // Allocate scratch buffers
    mSilenceBuffer.resize(maxFrameCount, Sample{0});
    mDiscardBuffer.resize(maxFrameCount, Sample{0});

    mPlugin.prepare(sampleRate, static_cast<int>(maxFrameCount));
    return true;
  }

  void deactivate()
  {
    mPlugin.reset();
    mSilenceBuffer.clear();
    mDiscardBuffer.clear();
  }

  clap_process_status process(const clap_process* processContext)
  {
    // Clear MIDI events from previous block
    mMidiEvents.clear();

    // Process input events (parameter changes and MIDI)
    processInputEvents(processContext->in_events);

    const auto frameCount = processContext->frames_count;
    if (frameCount == 0)
    {
      return CLAP_PROCESS_CONTINUE;
    }

    // Build input buffer view
    std::size_t inputChannelIndex = 0;
    for (std::size_t busIdx = 0; busIdx < PluginType::inputBusCount(); ++busIdx)
    {
      const auto busInfo = PluginType::inputBusInfo(busIdx);
      const auto hostChannels = (busIdx < processContext->audio_inputs_count)
                                  ? processContext->audio_inputs[busIdx].channel_count
                                  : 0u;

      const auto channelsToProvide = busInfo.isFlexible()
                                       ? static_cast<std::size_t>(hostChannels)
                                       : static_cast<std::size_t>(busInfo.channelCount);

      for (std::size_t ch = 0; ch < channelsToProvide; ++ch)
      {
        if (busIdx < processContext->audio_inputs_count &&
            ch < processContext->audio_inputs[busIdx].channel_count)
        {
          if constexpr (std::is_same_v<Sample, double>)
            mInputChannelPointers[inputChannelIndex] = processContext->audio_inputs[busIdx].data64[ch];
          else
            mInputChannelPointers[inputChannelIndex] = processContext->audio_inputs[busIdx].data32[ch];
        }
        else
        {
          mInputChannelPointers[inputChannelIndex] = mSilenceBuffer.data();
        }
        ++inputChannelIndex;
      }
    }

    const auto actualInputChannels = inputChannelIndex;

    // Build output buffer view
    std::size_t outputChannelIndex = 0;
    for (std::size_t busIdx = 0; busIdx < PluginType::outputBusCount(); ++busIdx)
    {
      const auto busInfo = PluginType::outputBusInfo(busIdx);
      const auto hostChannels = (busIdx < processContext->audio_outputs_count)
                                  ? processContext->audio_outputs[busIdx].channel_count
                                  : 0u;

      const auto channelsToProvide = busInfo.isFlexible()
                                       ? static_cast<std::size_t>(hostChannels)
                                       : static_cast<std::size_t>(busInfo.channelCount);

      for (std::size_t ch = 0; ch < channelsToProvide; ++ch)
      {
        if (busIdx < processContext->audio_outputs_count &&
            ch < processContext->audio_outputs[busIdx].channel_count)
        {
          if constexpr (std::is_same_v<Sample, double>)
            mOutputChannelPointers[outputChannelIndex] = processContext->audio_outputs[busIdx].data64[ch];
          else
            mOutputChannelPointers[outputChannelIndex] = processContext->audio_outputs[busIdx].data32[ch];
        }
        else
        {
          mOutputChannelPointers[outputChannelIndex] = mDiscardBuffer.data();
        }
        ++outputChannelIndex;
      }
    }

    const auto actualOutputChannels = outputChannelIndex;

    // Create buffer views and process
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const Sample* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(actualInputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(),
      static_cast<choc::buffer::ChannelCount>(actualOutputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount));

    // Hand the host transport (tempo, play state, song position) to the plugin
    if constexpr (receivesTransport<PluginType>())
    {
      mPlugin.setTransport(mplug::clap::makeTransportInfo(processContext->transport, mSampleRate));
    }

    // Call appropriate process variant based on plugin capabilities
    if constexpr (processesMidi<PluginType>())
    {
      mPlugin.process(inputView, outputView, MidiEventsView(mMidiEvents));
    }
    else
    {
      mPlugin.process(inputView, outputView);
    }

    // Send the plugin's generated MIDI to the host
    if constexpr (generatesMidi<PluginType>())
    {
      mplug::clap::pushMidiOutput(processContext->out_events, mPlugin.midiOutput(), frameCount, mSendNotesAsMidi);
    }

    return CLAP_PROCESS_CONTINUE;
  }

  const void* getExtension(const char* id)
  {
    if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0)
    {
      return &sAudioPortsExtension;
    }
    if (std::strcmp(id, CLAP_EXT_PARAMS) == 0 && PluginType::parameterCount() > 0)
    {
      return &sParamsExtension;
    }
    if (std::strcmp(id, CLAP_EXT_STATE) == 0)
    {
      return &sStateExtension;
    }
    if constexpr (latency<PluginType>() > 0)
    {
      if (std::strcmp(id, CLAP_EXT_LATENCY) == 0)
      {
        return &sLatencyExtension;
      }
    }
    if constexpr (hasTail<PluginType>())
    {
      if (std::strcmp(id, CLAP_EXT_TAIL) == 0)
      {
        return &sTailExtension;
      }
    }
    if constexpr (processesMidi<PluginType>())
    {
      if (std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0)
      {
        return &sNotePortsExtension;
      }
    }
    return nullptr;
  }

  // WCLAP uses a simple memory-based event layout instead of callbacks:
  // Offset 0: event count (uint32)
  // Offset 4: pointer to event buffer (uint32)
  // Events are stored contiguously in the buffer, each starting with clap_event_header
  void processInputEvents(const clap_input_events* events)
  {
    if (!events)
    {
      return;
    }

    // Read event count and buffer pointer from simple layout
    const auto* eventData = reinterpret_cast<const uint32_t*>(events);
    const auto eventCount = eventData[0];
    const auto* eventBuffer = reinterpret_cast<const uint8_t*>(eventData[1]);

    if (eventCount == 0 || !eventBuffer)
    {
      return;
    }

    // Iterate through contiguous events in buffer
    const uint8_t* ptr = eventBuffer;
    for (uint32_t i = 0; i < eventCount; ++i)
    {
      const auto* header = reinterpret_cast<const clap_event_header*>(ptr);
      if (!header || header->space_id != CLAP_CORE_EVENT_SPACE_ID)
      {
        ptr += header ? header->size : 48;  // Skip unknown events
        continue;
      }

      if (header->type == CLAP_EVENT_PARAM_VALUE)
      {
        const auto* event = reinterpret_cast<const clap_event_param_value*>(header);
        if (event->param_id < PluginType::parameterCount())
        {
          mPlugin.setParameterValue(static_cast<std::size_t>(event->param_id), event->value);
        }
      }
      else if (header->type == CLAP_EVENT_NOTE_ON)
      {
        const auto* event = reinterpret_cast<const clap_event_note*>(header);
        mMidiEvents.push_back(MidiEvent::noteOn(
          static_cast<uint8_t>(event->channel),
          static_cast<uint8_t>(event->key),
          static_cast<float>(event->velocity),
          static_cast<int32_t>(header->time)));
      }
      else if (header->type == CLAP_EVENT_NOTE_OFF)
      {
        const auto* event = reinterpret_cast<const clap_event_note*>(header);
        mMidiEvents.push_back(MidiEvent::noteOff(
          static_cast<uint8_t>(event->channel),
          static_cast<uint8_t>(event->key),
          0.0f,
          static_cast<int32_t>(header->time)));
      }

      ptr += header->size;
    }
  }

  // Audio Ports Extension
  static uint32_t audioPortsCount(const clap_plugin* plugin, bool isInput)
  {
    return static_cast<uint32_t>(isInput ? PluginType::inputBusCount() : PluginType::outputBusCount());
  }

  static bool audioPortsGet(const clap_plugin* plugin, uint32_t index, bool isInput, clap_audio_port_info* info)
  {
    const auto busCount = isInput ? PluginType::inputBusCount() : PluginType::outputBusCount();
    if (index >= busCount)
    {
      return false;
    }

    const auto busInfo = isInput ? PluginType::inputBusInfo(index) : PluginType::outputBusInfo(index);

    info->id = index;
    const auto nameLen = std::min(busInfo.name.size(), static_cast<std::size_t>(CLAP_NAME_SIZE - 1));
    std::memcpy(info->name, busInfo.name.data(), nameLen);
    info->name[nameLen] = '\0';

    info->channel_count = static_cast<uint32_t>(busInfo.channelCount);
    info->flags = (busInfo.isMain() && index == 0) ? CLAP_AUDIO_PORT_IS_MAIN : 0;

    if (busInfo.channelCount == 1)
      info->port_type = CLAP_PORT_MONO;
    else if (busInfo.channelCount == 2)
      info->port_type = CLAP_PORT_STEREO;
    else
      info->port_type = nullptr;

    info->in_place_pair = CLAP_INVALID_ID;
    return true;
  }

  static constexpr clap_plugin_audio_ports sAudioPortsExtension = {
    .count = audioPortsCount,
    .get = audioPortsGet,
  };

  // Parameters Extension
  static uint32_t paramsCount(const clap_plugin* plugin)
  {
    return static_cast<uint32_t>(PluginType::parameterCount());
  }

  static bool paramsGetInfo(const clap_plugin* plugin, uint32_t index, clap_param_info* info)
  {
    if (index >= PluginType::parameterCount())
    {
      return false;
    }

    const auto paramInfo = PluginType::parameterInfo(index);

    info->id = static_cast<clap_id>(index);
    info->cookie = nullptr;

    const auto nameLen = std::min(paramInfo.name.size(), static_cast<std::size_t>(CLAP_NAME_SIZE - 1));
    std::memcpy(info->name, paramInfo.name.data(), nameLen);
    info->name[nameLen] = '\0';
    info->module[0] = '\0';

    info->min_value = paramInfo.minValue;
    info->max_value = paramInfo.maxValue;
    info->default_value = paramInfo.defaultValue;

    info->flags = CLAP_PARAM_REQUIRES_PROCESS;
    if (paramInfo.isStepped())
      info->flags |= CLAP_PARAM_IS_STEPPED;
    if (paramInfo.isAutomatable())
      info->flags |= CLAP_PARAM_IS_AUTOMATABLE;
    if (paramInfo.isHidden())
      info->flags |= CLAP_PARAM_IS_HIDDEN;
    if (paramInfo.isReadOnly())
      info->flags |= CLAP_PARAM_IS_READONLY;
    if (paramInfo.isBypass())
      info->flags |= CLAP_PARAM_IS_BYPASS;

    return true;
  }

  static bool paramsGetValue(const clap_plugin* plugin, clap_id paramId, double* value)
  {
    if (paramId >= PluginType::parameterCount())
    {
      return false;
    }
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    *value = self->mPlugin.getParameterValue(static_cast<std::size_t>(paramId));
    return true;
  }

  static bool paramsValueToText(const clap_plugin* plugin, clap_id paramId, double value, char* display, uint32_t size)
  {
    if (paramId >= PluginType::parameterCount() || size == 0)
    {
      return false;
    }

    const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(paramId));
    int written = 0;

    switch (paramInfo.unit)
    {
      case ParameterUnit::Decibels:
        written = std::snprintf(display, size, "%.2f dB", value);
        break;
      case ParameterUnit::Percent:
        written = std::snprintf(display, size, "%.1f%%", value);
        break;
      case ParameterUnit::Hertz:
        if (value >= 1000.0)
          written = std::snprintf(display, size, "%.2f kHz", value / 1000.0);
        else
          written = std::snprintf(display, size, "%.1f Hz", value);
        break;
      case ParameterUnit::Milliseconds:
        written = std::snprintf(display, size, "%.1f ms", value);
        break;
      case ParameterUnit::Seconds:
        written = std::snprintf(display, size, "%.2f s", value);
        break;
      default:
        written = std::snprintf(display, size, "%.2f", value);
        break;
    }

    return written > 0 && static_cast<uint32_t>(written) < size;
  }

  static bool paramsTextToValue(const clap_plugin* plugin, clap_id paramId, const char* display, double* value)
  {
    if (paramId >= PluginType::parameterCount())
    {
      return false;
    }

    char* end = nullptr;
    const double parsed = std::strtod(display, &end);
    if (end == display)
    {
      return false;
    }

    while (end && (*end == ' ' || *end == '\t'))
      ++end;

    if (end && (*end == 'k' || *end == 'K'))
      *value = parsed * 1000.0;
    else
      *value = parsed;

    const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(paramId));
    *value = std::clamp(*value, paramInfo.minValue, paramInfo.maxValue);

    return true;
  }

  static void paramsFlush(const clap_plugin* plugin, const clap_input_events* in, const clap_output_events* out)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    self->processInputEvents(in);
  }

  static constexpr clap_plugin_params sParamsExtension = {
    .count = paramsCount,
    .get_info = paramsGetInfo,
    .get_value = paramsGetValue,
    .value_to_text = paramsValueToText,
    .text_to_value = paramsTextToValue,
    .flush = paramsFlush,
  };

  // State Extension
  static bool stateSave(const clap_plugin* plugin, const clap_ostream* stream)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);
    auto blob = mplug::serializeState(self->mPlugin);
    std::size_t offset = 0;

    while (offset < blob.size())
    {
      auto written = stream->write(stream, blob.data() + offset, blob.size() - offset);
      if (written <= 0)
      {
        return false;
      }
      offset += static_cast<std::size_t>(written);
    }

    return true;
  }

  static bool stateLoad(const clap_plugin* plugin, const clap_istream* stream)
  {
    auto* self = static_cast<WClapAdapter*>(plugin->plugin_data);

    std::vector<uint8_t> blob;
    uint8_t buffer[4096];

    while (true)
    {
      auto bytesRead = stream->read(stream, buffer, sizeof(buffer));
      if (bytesRead < 0)
      {
        return false;
      }
      if (bytesRead == 0)
      {
        break;
      }
      blob.insert(blob.end(), buffer, buffer + bytesRead);
    }

    return mplug::deserializeState(self->mPlugin, blob.data(), blob.size());
  }

  static constexpr clap_plugin_state sStateExtension = {
    .save = stateSave,
    .load = stateLoad,
  };

  // Note Ports Extension
  static uint32_t notePortsCount(const clap_plugin* plugin, bool isInput)
  {
    if constexpr (processesMidi<PluginType>())
    {
      if (isInput)
        return 1;
      if constexpr (requires { { PluginType::generatesMidi() } -> std::convertible_to<bool>; })
        return PluginType::generatesMidi() ? 1 : 0;
    }
    return 0;
  }

  static bool notePortsGet(const clap_plugin* plugin, uint32_t index, bool isInput, clap_note_port_info* info)
  {
    if constexpr (!processesMidi<PluginType>())
    {
      return false;
    }
    else
    {
      if (index != 0)
        return false;

      info->id = isInput ? 0 : 1;
      info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
      info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
      std::strncpy(info->name, isInput ? "MIDI In" : "MIDI Out", CLAP_NAME_SIZE);

      return true;
    }
  }

  static constexpr clap_plugin_note_ports sNotePortsExtension = {
    .count = notePortsCount,
    .get = notePortsGet,
  };

  // Latency Extension
  static uint32_t latencyGet(const clap_plugin* /*plugin*/)
  {
    return latency<PluginType>();
  }

  static constexpr clap_plugin_latency sLatencyExtension = {
    .get = latencyGet,
  };

  // Tail Extension
  static uint32_t tailGet(const clap_plugin* plugin)
  {
    const auto* self = static_cast<const WClapAdapter*>(plugin->plugin_data);
    return tailSamples(self->mPlugin, self->mSampleRate);
  }

  static constexpr clap_plugin_tail sTailExtension = {
    .get = tailGet,
  };

  // Member variables
  const clap_plugin_descriptor* mDescriptor;
  const clap_host* mHost;
  clap_plugin mClapPlugin{};
  PluginType mPlugin;

  double mSampleRate = 44100.0;
  uint32_t mMaxFrameCount = 1024;
  bool mSendNotesAsMidi = false;  // Host takes MIDI but not CLAP note events
  std::vector<const Sample*> mInputChannelPointers;
  std::vector<Sample*> mOutputChannelPointers;
  std::vector<Sample> mSilenceBuffer;
  std::vector<Sample> mDiscardBuffer;
  std::vector<MidiEvent> mMidiEvents;
};

}  // namespace mplug::wclap
