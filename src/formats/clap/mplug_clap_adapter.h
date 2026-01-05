#pragma once

#include <mplug/mplug_plugin.h>

#include <clap/helpers/plugin.hh>
#include <clap/helpers/plugin.hxx>

#include <algorithm>
#include <cstring>
#include <vector>

namespace mplug::clap
{

template<Plugin PluginType>
class ClapAdapter : public ::clap::helpers::Plugin<::clap::helpers::MisbehaviourHandler::Terminate,
                                                   ::clap::helpers::CheckingLevel::Minimal>
{
public:
  using Base = ::clap::helpers::Plugin<::clap::helpers::MisbehaviourHandler::Terminate,
                                       ::clap::helpers::CheckingLevel::Minimal>;

  ClapAdapter(const clap_plugin_descriptor* descriptor, const clap_host* host)
    : Base(descriptor, host)
  {
    // Pre-allocate channel pointer arrays
    const auto inputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto outputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(inputChannels);
    mOutputChannelPointers.resize(outputChannels);
  }

protected:
  // Lifecycle
  bool activate(double sampleRate, uint32_t minFrameCount, uint32_t maxFrameCount) noexcept override
  {
    mSampleRate = sampleRate;
    mMaxFrameCount = maxFrameCount;
    mPlugin.prepare(sampleRate, static_cast<int>(maxFrameCount));
    return true;
  }

  void deactivate() noexcept override
  {
    mPlugin.reset();
  }

  bool startProcessing() noexcept override
  {
    return true;
  }

  void stopProcessing() noexcept override
  {
  }

  void reset() noexcept override
  {
    mPlugin.reset();
  }

  clap_process_status process(const clap_process* processContext) noexcept override
  {
    // Process input events (parameter changes)
    processInputEvents(processContext->in_events);

    // Get frame count
    const auto frameCount = processContext->frames_count;
    if (frameCount == 0)
    {
      return CLAP_PROCESS_CONTINUE;
    }

    // Build input buffer view
    const auto inputChannels = std::min(static_cast<std::size_t>(totalInputChannels<PluginType>()),
                                        getActiveInputChannels(processContext));
    for (std::size_t ch = 0; ch < inputChannels; ++ch)
    {
      const auto [portIndex, channelIndex] = getInputPortAndChannel(ch);
      if (portIndex < processContext->audio_inputs_count)
      {
        const auto& buffer = processContext->audio_inputs[portIndex];
        if (channelIndex < buffer.channel_count && buffer.data32)
        {
          mInputChannelPointers[ch] = buffer.data32[channelIndex];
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
    const auto outputChannels = std::min(static_cast<std::size_t>(totalOutputChannels<PluginType>()),
                                         getActiveOutputChannels(processContext));
    for (std::size_t ch = 0; ch < outputChannels; ++ch)
    {
      const auto [portIndex, channelIndex] = getOutputPortAndChannel(ch);
      if (portIndex < processContext->audio_outputs_count)
      {
        auto& buffer = processContext->audio_outputs[portIndex];
        if (channelIndex < buffer.channel_count && buffer.data32)
        {
          mOutputChannelPointers[ch] = buffer.data32[channelIndex];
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
      static_cast<choc::buffer::FrameCount>(frameCount));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(),
      static_cast<choc::buffer::ChannelCount>(outputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount));

    // Process audio
    mPlugin.process(inputView, outputView);

    return CLAP_PROCESS_CONTINUE;
  }

  // Audio Ports Extension
  bool implementsAudioPorts() const noexcept override
  {
    return true;
  }

  uint32_t audioPortsCount(bool isInput) const noexcept override
  {
    return static_cast<uint32_t>(isInput ? PluginType::inputBusCount() : PluginType::outputBusCount());
  }

  bool audioPortsInfo(uint32_t index, bool isInput, clap_audio_port_info* info) const noexcept override
  {
    if (isInput)
    {
      if (index >= PluginType::inputBusCount())
      {
        return false;
      }
      const auto busInfo = PluginType::inputBusInfo(index);
      fillAudioPortInfo(info, index, busInfo, true);
    }
    else
    {
      if (index >= PluginType::outputBusCount())
      {
        return false;
      }
      const auto busInfo = PluginType::outputBusInfo(index);
      fillAudioPortInfo(info, index, busInfo, false);
    }
    return true;
  }

  // Parameters Extension
  bool implementsParams() const noexcept override
  {
    return PluginType::parameterCount() > 0;
  }

  uint32_t paramsCount() const noexcept override
  {
    return static_cast<uint32_t>(PluginType::parameterCount());
  }

  bool paramsInfo(uint32_t paramIndex, clap_param_info* info) const noexcept override
  {
    if (paramIndex >= PluginType::parameterCount())
    {
      return false;
    }

    const auto paramInfo = PluginType::parameterInfo(paramIndex);

    info->id = static_cast<clap_id>(paramIndex);
    info->cookie = nullptr;

    // Copy name
    const auto nameLen = std::min(paramInfo.name.size(), static_cast<std::size_t>(CLAP_NAME_SIZE - 1));
    std::memcpy(info->name, paramInfo.name.data(), nameLen);
    info->name[nameLen] = '\0';

    // Empty module path (flat parameter list)
    info->module[0] = '\0';

    info->min_value = paramInfo.minValue;
    info->max_value = paramInfo.maxValue;
    info->default_value = paramInfo.defaultValue;

    // Map flags
    info->flags = 0;
    if (paramInfo.isStepped())
    {
      info->flags |= CLAP_PARAM_IS_STEPPED;
    }
    if (paramInfo.isAutomatable())
    {
      info->flags |= CLAP_PARAM_IS_AUTOMATABLE;
    }
    if (paramInfo.isHidden())
    {
      info->flags |= CLAP_PARAM_IS_HIDDEN;
    }
    if (paramInfo.isReadOnly())
    {
      info->flags |= CLAP_PARAM_IS_READONLY;
    }
    if (paramInfo.isBypass())
    {
      info->flags |= CLAP_PARAM_IS_BYPASS;
    }

    // Most parameters require processing
    info->flags |= CLAP_PARAM_REQUIRES_PROCESS;

    return true;
  }

  bool paramsValue(clap_id paramId, double* value) noexcept override
  {
    if (paramId >= PluginType::parameterCount())
    {
      return false;
    }
    *value = mPlugin.getParameterValue(static_cast<std::size_t>(paramId));
    return true;
  }

  bool paramsValueToText(clap_id paramId, double value, char* display, uint32_t size) noexcept override
  {
    if (paramId >= PluginType::parameterCount() || size == 0)
    {
      return false;
    }

    // Simple default formatting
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
        {
          written = std::snprintf(display, size, "%.2f kHz", value / 1000.0);
        }
        else
        {
          written = std::snprintf(display, size, "%.1f Hz", value);
        }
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

  bool paramsTextToValue(clap_id paramId, const char* display, double* value) noexcept override
  {
    if (paramId >= PluginType::parameterCount())
    {
      return false;
    }

    // Simple parsing - just extract the number
    char* end = nullptr;
    const double parsed = std::strtod(display, &end);
    if (end == display)
    {
      return false;
    }

    // Skip whitespace after number
    while (end && (*end == ' ' || *end == '\t'))
    {
      ++end;
    }

    // Handle "kHz" suffix
    if (end && (*end == 'k' || *end == 'K'))
    {
      *value = parsed * 1000.0;
    }
    else
    {
      *value = parsed;
    }

    // Clamp to valid range
    const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(paramId));
    *value = std::clamp(*value, paramInfo.minValue, paramInfo.maxValue);

    return true;
  }

  void paramsFlush(const clap_input_events* in, const clap_output_events* out) noexcept override
  {
    (void)out;
    processInputEvents(in);
  }

  // State Extension
  bool implementsState() const noexcept override
  {
    return true;
  }

  bool stateSave(const clap_ostream* stream) noexcept override
  {
    // Simple binary format: magic + version + parameter values
    constexpr uint32_t kMagic = 0x4D504C47;  // "MPLG"
    constexpr uint32_t kVersion = 1;

    if (stream->write(stream, &kMagic, sizeof(kMagic)) != sizeof(kMagic))
    {
      return false;
    }
    if (stream->write(stream, &kVersion, sizeof(kVersion)) != sizeof(kVersion))
    {
      return false;
    }

    // Write parameter count
    const uint32_t paramCount = static_cast<uint32_t>(PluginType::parameterCount());
    if (stream->write(stream, &paramCount, sizeof(paramCount)) != sizeof(paramCount))
    {
      return false;
    }

    // Write each parameter value
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      const double value = mPlugin.getParameterValue(i);
      if (stream->write(stream, &value, sizeof(value)) != sizeof(value))
      {
        return false;
      }
    }

    return true;
  }

  bool stateLoad(const clap_istream* stream) noexcept override
  {
    // Read and verify magic
    uint32_t magic = 0;
    if (stream->read(stream, &magic, sizeof(magic)) != sizeof(magic))
    {
      return false;
    }
    if (magic != 0x4D504C47)
    {
      return false;
    }

    // Read version
    uint32_t version = 0;
    if (stream->read(stream, &version, sizeof(version)) != sizeof(version))
    {
      return false;
    }
    if (version != 1)
    {
      return false;
    }

    // Read parameter count
    uint32_t paramCount = 0;
    if (stream->read(stream, &paramCount, sizeof(paramCount)) != sizeof(paramCount))
    {
      return false;
    }

    // Read parameter values
    const auto actualCount = std::min(static_cast<std::size_t>(paramCount), PluginType::parameterCount());
    for (std::size_t i = 0; i < actualCount; ++i)
    {
      double value = 0.0;
      if (stream->read(stream, &value, sizeof(value)) != sizeof(value))
      {
        return false;
      }
      mPlugin.setParameterValue(i, value);
    }

    // Skip extra parameters if state has more than plugin
    for (std::size_t i = actualCount; i < paramCount; ++i)
    {
      double value = 0.0;
      if (stream->read(stream, &value, sizeof(value)) != sizeof(value))
      {
        return false;
      }
    }

    return true;
  }

  // Note Ports Extension (for MIDI plugins)
  bool implementsNotePorts() const noexcept override
  {
    return processesMidi<PluginType>();
  }

  uint32_t notePortsCount(bool isInput) const noexcept override
  {
    if constexpr (processesMidi<PluginType>())
    {
      // One input port for MIDI input
      if (isInput)
      {
        return 1;
      }
      // One output port if plugin generates MIDI
      if constexpr (requires { { PluginType::generatesMidi() } -> std::convertible_to<bool>; })
      {
        return PluginType::generatesMidi() ? 1 : 0;
      }
      return 0;
    }
    return 0;
  }

  bool notePortsInfo(uint32_t index, bool isInput, clap_note_port_info* info) const noexcept override
  {
    if constexpr (!processesMidi<PluginType>())
    {
      return false;
    }
    else
    {
      if (index != 0)
      {
        return false;
      }

      info->id = isInput ? 0 : 1;
      info->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
      info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;

      if (isInput)
      {
        std::strncpy(info->name, "MIDI In", CLAP_NAME_SIZE);
      }
      else
      {
        std::strncpy(info->name, "MIDI Out", CLAP_NAME_SIZE);
      }

      return true;
    }
  }

private:
  void processInputEvents(const clap_input_events* events)
  {
    if (!events)
    {
      return;
    }

    const auto eventCount = events->size(events);
    for (uint32_t i = 0; i < eventCount; ++i)
    {
      const auto* header = events->get(events, i);
      if (!header)
      {
        continue;
      }

      if (header->space_id != CLAP_CORE_EVENT_SPACE_ID)
      {
        continue;
      }

      switch (header->type)
      {
        case CLAP_EVENT_PARAM_VALUE:
        {
          const auto* event = reinterpret_cast<const clap_event_param_value*>(header);
          if (event->param_id < PluginType::parameterCount())
          {
            mPlugin.setParameterValue(static_cast<std::size_t>(event->param_id), event->value);
          }
          break;
        }
        // Note events would be processed here for instruments/MIDI plugins
        default:
          break;
      }
    }
  }

  void fillAudioPortInfo(clap_audio_port_info* info, uint32_t index, const BusInfo& busInfo, bool isInput) const
  {
    info->id = index;

    // Copy name
    const auto nameLen = std::min(busInfo.name.size(), static_cast<std::size_t>(CLAP_NAME_SIZE - 1));
    std::memcpy(info->name, busInfo.name.data(), nameLen);
    info->name[nameLen] = '\0';

    info->channel_count = static_cast<uint32_t>(busInfo.channelCount);

    // Flags
    info->flags = 0;
    if (busInfo.isMain() && index == 0)
    {
      info->flags |= CLAP_AUDIO_PORT_IS_MAIN;
    }

    // Port type based on channel count
    if (busInfo.channelCount == 1)
    {
      info->port_type = CLAP_PORT_MONO;
    }
    else if (busInfo.channelCount == 2)
    {
      info->port_type = CLAP_PORT_STEREO;
    }
    else
    {
      info->port_type = nullptr;  // Arbitrary channel count
    }

    // In-place processing: pair input 0 with output 0, etc.
    if (isInput && index < PluginType::outputBusCount())
    {
      info->in_place_pair = index;
    }
    else if (!isInput && index < PluginType::inputBusCount())
    {
      info->in_place_pair = index;
    }
    else
    {
      info->in_place_pair = CLAP_INVALID_ID;
    }
  }

  std::size_t getActiveInputChannels(const clap_process* processContext) const
  {
    std::size_t total = 0;
    for (uint32_t i = 0; i < processContext->audio_inputs_count; ++i)
    {
      total += processContext->audio_inputs[i].channel_count;
    }
    return total;
  }

  std::size_t getActiveOutputChannels(const clap_process* processContext) const
  {
    std::size_t total = 0;
    for (uint32_t i = 0; i < processContext->audio_outputs_count; ++i)
    {
      total += processContext->audio_outputs[i].channel_count;
    }
    return total;
  }

  std::pair<std::size_t, std::size_t> getInputPortAndChannel(std::size_t flatChannel) const
  {
    std::size_t accumulated = 0;
    for (std::size_t port = 0; port < PluginType::inputBusCount(); ++port)
    {
      const auto channels = static_cast<std::size_t>(PluginType::inputBusInfo(port).channelCount);
      if (flatChannel < accumulated + channels)
      {
        return {port, flatChannel - accumulated};
      }
      accumulated += channels;
    }
    return {0, 0};
  }

  std::pair<std::size_t, std::size_t> getOutputPortAndChannel(std::size_t flatChannel) const
  {
    std::size_t accumulated = 0;
    for (std::size_t port = 0; port < PluginType::outputBusCount(); ++port)
    {
      const auto channels = static_cast<std::size_t>(PluginType::outputBusInfo(port).channelCount);
      if (flatChannel < accumulated + channels)
      {
        return {port, flatChannel - accumulated};
      }
      accumulated += channels;
    }
    return {0, 0};
  }

  PluginType mPlugin;
  double mSampleRate = 44100.0;
  uint32_t mMaxFrameCount = 1024;
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
};

}  // namespace mplug::clap
