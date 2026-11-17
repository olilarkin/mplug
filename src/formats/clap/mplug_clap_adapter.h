#pragma once

#include <mplug/mplug_editor_host.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>

#include <clap/ext/gui.h>
#include <clap/helpers/plugin.hh>
#include <clap/helpers/plugin.hxx>

#include "mplug_clap_midi.h"
#include "mplug_clap_transport.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <type_traits>
#include <vector>

namespace mplug::clap
{

template<Plugin PluginType>
class ClapAdapter : public ::clap::helpers::Plugin<::clap::helpers::MisbehaviourHandler::Terminate,
                                                   ::clap::helpers::CheckingLevel::Minimal>,
                    public mplug::EditorHost
{
  using Sample = SampleTypeOf<PluginType>;

public:
  using Base = ::clap::helpers::Plugin<::clap::helpers::MisbehaviourHandler::Terminate,
                                       ::clap::helpers::CheckingLevel::Minimal>;

  ClapAdapter(const clap_plugin_descriptor* descriptor, const clap_host* host)
    : Base(descriptor, host)
  {
    MPLUG_RTSAN_INIT();

    // Pre-allocate channel pointer arrays for maximum configuration
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);

    // Initialize active channel counts to defaults
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      mActiveInputChannels.push_back(PluginType::inputBusInfo(i).channelCount);
    }
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      mActiveOutputChannels.push_back(PluginType::outputBusInfo(i).channelCount);
    }

    // Pre-size the parameter sync queues so process() never allocates.
    mEditorParamFifo.reset(mplug::kEditorParameterQueueCapacity);   // host -> UI
    mOutEventFifo.reset(mplug::kEditorParameterQueueCapacity);      // UI  -> host
  }

public:
  //--- mplug::EditorHost (called on the UI/message thread) ---
  // CLAP parameter values are plain (un-normalized), matching the plugin, so no
  // conversion is needed. Edits are queued and emitted to the host as output
  // events during the next process()/paramsFlush; request a flush so the host
  // pulls them even when the plugin is idle.
  void beginParameterGesture(std::size_t index) override
  {
    if (index >= PluginType::parameterCount())
      return;
    mOutEventFifo.push({OutEvent::Kind::GestureBegin, index, 0.0});
    requestParamFlush();
  }

  void performParameterEdit(std::size_t index, double plainValue) override
  {
    if (index >= PluginType::parameterCount())
      return;
    mPlugin.setParameterValue(index, plainValue);   // DSP follows immediately
    mOutEventFifo.push({OutEvent::Kind::Value, index, plainValue});
    requestParamFlush();
  }

  void endParameterGesture(std::size_t index) override
  {
    if (index >= PluginType::parameterCount())
      return;
    mOutEventFifo.push({OutEvent::Kind::GestureEnd, index, 0.0});
    requestParamFlush();
  }

  bool popParameterChange(mplug::ParameterChange& out) override
  {
    return mEditorParamFifo.pop(out);
  }

  bool consumeFullRefresh() override { return mEditorNeedsFullRefresh.exchange(false); }

  mplug::EditorHost* getEditorHost() { return this; }

protected:
  // Lifecycle
  bool activate(double sampleRate, uint32_t minFrameCount, uint32_t maxFrameCount) noexcept override
  {
    (void)minFrameCount;
    mSampleRate = sampleRate;
    mMaxFrameCount = maxFrameCount;

    // Ask the host (main thread) which note dialect it takes, for MIDI output
    if constexpr (generatesMidi<PluginType>())
    {
      mSendNotesAsMidi = hostNeedsNotesAsMidi(_host.host());
    }

    // Allocate scratch buffers for silence/discard
    mSilenceBuffer.resize(maxFrameCount, Sample{0});
    mDiscardBuffer.resize(maxFrameCount, Sample{0});

    mPlugin.prepare(sampleRate, static_cast<int>(maxFrameCount));
    return true;
  }

  void deactivate() noexcept override
  {
    mPlugin.reset();
    mSilenceBuffer.clear();
    mDiscardBuffer.clear();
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
    MPLUG_RTSAN_SCOPED_REALTIME();

    // Process input events (parameter changes)
    processInputEvents(processContext->in_events);

    // Get frame count
    const auto frameCount = processContext->frames_count;
    if (frameCount == 0)
    {
      return CLAP_PROCESS_CONTINUE;
    }

    // Update active channel counts from host
    updateActiveChannels(processContext);

    // Build input buffer view
    // For fixed buses: provide silence for missing channels (plugin sees declared count)
    // For flexible buses: pass actual host channel count (plugin adapts)
    std::size_t inputChannelIndex = 0;

    for (std::size_t busIdx = 0; busIdx < PluginType::inputBusCount(); ++busIdx)
    {
      const auto busInfo = PluginType::inputBusInfo(busIdx);
      const auto hostChannels = (busIdx < processContext->audio_inputs_count)
                                  ? processContext->audio_inputs[busIdx].channel_count
                                  : 0u;

      // Flexible buses pass actual channel count; fixed buses pass declared count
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
          // Use silence for missing channels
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

      // Flexible buses pass actual channel count; fixed buses pass declared count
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
          // Use discard buffer for missing channels
          mOutputChannelPointers[outputChannelIndex] = mDiscardBuffer.data();
        }
        ++outputChannelIndex;
      }
    }

    const auto actualOutputChannels = outputChannelIndex;

    // Create choc buffer views with actual channel counts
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
      mPlugin.setTransport(makeTransportInfo(processContext->transport, mSampleRate));
    }

    // Process audio with MIDI events if plugin supports them
    if constexpr (hasMidiProcess<PluginType>())
    {
      mPlugin.process(inputView, outputView, MidiEventsView{mMidiEvents});
    }
    else
    {
      mPlugin.process(inputView, outputView);
    }

    // Emit any UI-originated parameter edits/gestures to the host.
    flushOutgoingEvents(processContext->out_events);

    // Send the plugin's generated MIDI to the host. This follows the parameter
    // events, which are all at time 0, so the output queue stays in time order.
    if constexpr (generatesMidi<PluginType>())
    {
      pushMidiOutput(processContext->out_events, mPlugin.midiOutput(), frameCount, mSendNotesAsMidi);
    }

    return CLAP_PROCESS_CONTINUE;
  }

  // Latency Extension
  bool implementsLatency() const noexcept override { return latency<PluginType>() > 0; }
  uint32_t latencyGet() const noexcept override { return latency<PluginType>(); }

  // Tail extension
  bool implementsTail() const noexcept override { return hasTail<PluginType>(); }
  uint32_t tailGet() const noexcept override { return tailSamples(mPlugin, mSampleRate); }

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

    // Per-unit formatting with the shared display precision (consistent with
    // the VST3/AU readouts). CLAP value-to-text is the complete display string,
    // so the unit label is included here.
    const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(paramId));
    const int prec = displayPrecision(paramInfo.unit);
    int written = 0;

    switch (paramInfo.unit)
    {
      case ParameterUnit::Decibels:
        written = std::snprintf(display, size, "%.*f dB", prec, value);
        break;
      case ParameterUnit::Percent:
        written = std::snprintf(display, size, "%.*f%%", prec, value);
        break;
      case ParameterUnit::Hertz:
        if (value >= 1000.0)
          written = std::snprintf(display, size, "%.2f kHz", value / 1000.0);
        else
          written = std::snprintf(display, size, "%.*f Hz", prec, value);
        break;
      case ParameterUnit::Milliseconds:
        written = std::snprintf(display, size, "%.*f ms", prec, value);
        break;
      case ParameterUnit::Seconds:
        written = std::snprintf(display, size, "%.*f s", prec, value);
        break;
      default:
        written = std::snprintf(display, size, "%.*f", prec, value);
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
    processInputEvents(in);
    flushOutgoingEvents(out);  // emit UI-originated edits to the host
  }

  // State Extension
  bool implementsState() const noexcept override
  {
    return true;
  }

  bool stateSave(const clap_ostream* stream) noexcept override
  {
    auto blob = mplug::serializeState(mPlugin);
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

  bool stateLoad(const clap_istream* stream) noexcept override
  {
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

    const bool ok = mplug::deserializeState(mPlugin, blob.data(), blob.size());
    if (ok)
      mEditorNeedsFullRefresh.store(true);  // editor re-reads all params
    return ok;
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

  // GUI Extension
  bool implementsGui() const noexcept override
  {
    return hasEditor<PluginType>();
  }

  bool guiIsApiSupported(const char* api, bool isFloating) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    if (isFloating)
    {
      return false;  // Only embedded windows for now
    }
#if defined(__APPLE__)
    return std::strcmp(api, CLAP_WINDOW_API_COCOA) == 0;
#elif defined(_WIN32)
    return std::strcmp(api, CLAP_WINDOW_API_WIN32) == 0;
#elif defined(__linux__)
    return std::strcmp(api, CLAP_WINDOW_API_X11) == 0;
#else
    return false;
#endif
  }

  bool guiGetPreferredApi(const char** api, bool* isFloating) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    *isFloating = false;
#if defined(__APPLE__)
    *api = CLAP_WINDOW_API_COCOA;
#elif defined(_WIN32)
    *api = CLAP_WINDOW_API_WIN32;
#elif defined(__linux__)
    *api = CLAP_WINDOW_API_X11;
#else
    return false;
#endif
    return true;
  }

  bool guiCreate(const char* api, bool isFloating) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    if (isFloating)
    {
      return false;
    }
    mEditorApi = api;
    mLogicalSize = defaultEditorSize<PluginType>();
    return true;
  }

  void guiDestroy() noexcept override
  {
    if constexpr (hasEditor<PluginType>())
    {
      if (mEditorView)
      {
        if constexpr (requires(PluginType& p) { p.destroyEditor(); })
        {
          mPlugin.destroyEditor();
        }
        mEditorView = nullptr;
      }
    }
  }

  bool guiSetScale(double scale) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    // Store scale factor for Windows DPI support
    mEditorScale = static_cast<float>(scale);
    if constexpr (requires(PluginType& p) { p.setEditorScale(float{}); })
    {
      mPlugin.setEditorScale(mEditorScale);
    }
    return true;
  }

  bool guiGetSize(uint32_t* width, uint32_t* height) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    // The win32 window API uses physical pixels; scale the logical size up by the
    // host-reported DPI factor (1.0 on macOS/Linux, whose APIs are logical).
    *width = static_cast<uint32_t>(toPhysicalPixels(mLogicalSize.width, dpiScale()));
    *height = static_cast<uint32_t>(toPhysicalPixels(mLogicalSize.height, dpiScale()));
    return true;
  }

  bool guiCanResize() const noexcept override
  {
    return editorResizable<PluginType>();
  }

  bool guiGetResizeHints(clap_gui_resize_hints_t* hints) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    constexpr auto def = defaultEditorSize<PluginType>();
    hints->can_resize_horizontally = editorResizable<PluginType>();
    hints->can_resize_vertically = editorResizable<PluginType>();
    hints->preserve_aspect_ratio = editorPreserveAspectRatio<PluginType>();
    hints->aspect_ratio_width = def.width > 0 ? static_cast<uint32_t>(def.width) : 1;
    hints->aspect_ratio_height = def.height > 0 ? static_cast<uint32_t>(def.height) : 1;
    return true;
  }

  bool guiAdjustSize(uint32_t* width, uint32_t* height) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    // Host proposes physical pixels; the plugin's constraints are in logical
    // pixels — convert down, clamp, convert back up.
    int w = toLogicalPixels(static_cast<int>(*width), dpiScale());
    int h = toLogicalPixels(static_cast<int>(*height), dpiScale());
    applyEditorSizeConstraints(mPlugin, w, h);
    *width = static_cast<uint32_t>(toPhysicalPixels(w, dpiScale()));
    *height = static_cast<uint32_t>(toPhysicalPixels(h, dpiScale()));
    return true;
  }

  bool guiSetSize(uint32_t width, uint32_t height) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    // The host gives the new size in physical pixels; remember the logical size so
    // it survives a later DPI-scale change, and hand the physical size to the
    // plugin's native child window.
    mLogicalSize.width = toLogicalPixels(static_cast<int>(width), dpiScale());
    mLogicalSize.height = toLogicalPixels(static_cast<int>(height), dpiScale());
    if constexpr (requires(PluginType& p) { p.onEditorResize(int{}, int{}); })
    {
      mPlugin.onEditorResize(static_cast<int>(width), static_cast<int>(height));
    }
    return true;
  }

  bool guiSetParent(const clap_window* window) noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    else
    {
      if (!window)
      {
        return false;
      }

      WindowType windowType = WindowType::Unknown;
      void* parentView = nullptr;

#if defined(__APPLE__)
      if (std::strcmp(window->api, CLAP_WINDOW_API_COCOA) == 0)
      {
        windowType = WindowType::Cocoa;
        parentView = window->cocoa;
      }
#elif defined(_WIN32)
      if (std::strcmp(window->api, CLAP_WINDOW_API_WIN32) == 0)
      {
        windowType = WindowType::Win32;
        parentView = window->win32;
      }
#elif defined(__linux__)
      if (std::strcmp(window->api, CLAP_WINDOW_API_X11) == 0)
      {
        windowType = WindowType::X11;
        parentView = reinterpret_cast<void*>(window->x11);
      }
#endif

      if (windowType == WindowType::Unknown)
      {
        return false;
      }

      // Hand the plugin its upward channel to the host before building the editor.
      if constexpr (requires(PluginType& p) { p.setEditorHost(static_cast<mplug::EditorHost*>(nullptr)); })
      {
        mPlugin.setEditorHost(getEditorHost());
      }

      mEditorView = mPlugin.createEditor(parentView, windowType);
      if (!mEditorView)
      {
        return false;
      }

      // Fit the native child window to the current physical size. Covers a host
      // that set the DPI scale after the plugin sized its window, or a backend
      // that sizes in logical pixels — guiGetSize() reports the scaled size, so
      // the child window must match it.
      if constexpr (requires(PluginType& p) { p.onEditorResize(int{}, int{}); })
      {
        mPlugin.onEditorResize(toPhysicalPixels(mLogicalSize.width, dpiScale()),
                               toPhysicalPixels(mLogicalSize.height, dpiScale()));
      }
      return true;
    }
  }

  bool guiSetTransient(const clap_window* window) noexcept override
  {
    (void)window;
    return false;  // Floating windows not supported
  }

  void guiSuggestTitle(const char* title) noexcept override
  {
    (void)title;  // Floating windows not supported
  }

  bool guiShow() noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    // View visibility is typically managed by the parent window
    return mEditorView != nullptr;
  }

  bool guiHide() noexcept override
  {
    if constexpr (!hasEditor<PluginType>())
    {
      return false;
    }
    return mEditorView != nullptr;
  }

private:
  void processInputEvents(const clap_input_events* events)
  {
    mMidiEvents.clear();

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
            mEditorParamFifo.push({static_cast<std::size_t>(event->param_id), event->value});  // host -> UI
          }
          break;
        }
        case CLAP_EVENT_NOTE_ON:
        {
          if constexpr (processesMidi<PluginType>())
          {
            const auto* event = reinterpret_cast<const clap_event_note*>(header);
            // CLAP velocity is 0.0 to 1.0
            mMidiEvents.push_back(MidiEvent::noteOn(
                static_cast<uint8_t>(event->channel),
                static_cast<uint8_t>(event->key),
                static_cast<float>(event->velocity),
                static_cast<int32_t>(header->time)));
          }
          break;
        }
        case CLAP_EVENT_NOTE_OFF:
        {
          if constexpr (processesMidi<PluginType>())
          {
            const auto* event = reinterpret_cast<const clap_event_note*>(header);
            mMidiEvents.push_back(MidiEvent::noteOff(
                static_cast<uint8_t>(event->channel),
                static_cast<uint8_t>(event->key),
                static_cast<float>(event->velocity),
                static_cast<int32_t>(header->time)));
          }
          break;
        }
        case CLAP_EVENT_MIDI:
        {
          if constexpr (processesMidi<PluginType>())
          {
            const auto* event = reinterpret_cast<const clap_event_midi*>(header);
            uint8_t status = event->data[0] & 0xF0;
            uint8_t channel = event->data[0] & 0x0F;

            if (status == 0x90 && event->data[2] > 0)  // Note On
            {
              mMidiEvents.push_back(MidiEvent::noteOn(
                  channel, event->data[1], event->data[2] / 127.0f,
                  static_cast<int32_t>(header->time)));
            }
            else if (status == 0x80 || (status == 0x90 && event->data[2] == 0))  // Note Off
            {
              mMidiEvents.push_back(MidiEvent::noteOff(
                  channel, event->data[1], event->data[2] / 127.0f,
                  static_cast<int32_t>(header->time)));
            }
            else if (status == 0xB0)  // Control Change
            {
              mMidiEvents.push_back(MidiEvent::controlChange(
                  channel, event->data[1], event->data[2] / 127.0f,
                  static_cast<int32_t>(header->time)));
            }
            else if (status == 0xE0)  // Pitch Bend
            {
              int pitchBend = (event->data[2] << 7) | event->data[1];
              float normalized = (pitchBend - 8192) / 8192.0f;
              mMidiEvents.push_back(MidiEvent::pitchBendEvent(
                  channel, normalized,
                  static_cast<int32_t>(header->time)));
            }
          }
          break;
        }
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

  void updateActiveChannels(const clap_process* processContext)
  {
    // Update active channel counts from host-provided buffers
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      if (i < processContext->audio_inputs_count)
      {
        mActiveInputChannels[i] = static_cast<int>(processContext->audio_inputs[i].channel_count);
      }
      else
      {
        mActiveInputChannels[i] = 0;
      }
    }

    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      if (i < processContext->audio_outputs_count)
      {
        mActiveOutputChannels[i] = static_cast<int>(processContext->audio_outputs[i].channel_count);
      }
      else
      {
        mActiveOutputChannels[i] = 0;
      }
    }
  }

  // A UI-originated edit queued for emission to the host as a CLAP output event.
  struct OutEvent
  {
    enum class Kind { GestureBegin, Value, GestureEnd };
    Kind kind;
    std::size_t index;
    double value;
  };

  // Ask the host to call paramsFlush soon so queued UI edits reach it even when
  // the plugin is idle. Guarded: the host may not implement the params extension.
  void requestParamFlush() noexcept
  {
    if (_host.canUseParams())
      _host.paramsRequestFlush();
  }

  // Drain queued UI edits into the host's output event stream. Called from
  // process() (audio thread) and paramsFlush() — CLAP guarantees these never
  // run concurrently, preserving the single-reader invariant.
  void flushOutgoingEvents(const clap_output_events* out) noexcept
  {
    if (!out)
      return;

    OutEvent e;
    while (mOutEventFifo.pop(e))
    {
      if (e.kind == OutEvent::Kind::Value)
      {
        clap_event_param_value ev{};
        ev.header.size = sizeof(ev);
        ev.header.time = 0;
        ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        ev.header.type = CLAP_EVENT_PARAM_VALUE;
        ev.header.flags = 0;
        ev.param_id = static_cast<clap_id>(e.index);
        ev.cookie = nullptr;
        ev.note_id = -1;
        ev.port_index = -1;
        ev.channel = -1;
        ev.key = -1;
        ev.value = e.value;
        out->try_push(out, &ev.header);
      }
      else
      {
        clap_event_param_gesture ev{};
        ev.header.size = sizeof(ev);
        ev.header.time = 0;
        ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
        ev.header.type = (e.kind == OutEvent::Kind::GestureBegin) ? CLAP_EVENT_PARAM_GESTURE_BEGIN
                                                                  : CLAP_EVENT_PARAM_GESTURE_END;
        ev.header.flags = 0;
        ev.param_id = static_cast<clap_id>(e.index);
        out->try_push(out, &ev.header);
      }
    }
  }

  PluginType mPlugin;
  double mSampleRate = 44100.0;
  uint32_t mMaxFrameCount = 1024;
  bool mSendNotesAsMidi = false;  // Host takes MIDI but not CLAP note events

  // Bidirectional editor parameter sync.
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::ParameterChange> mEditorParamFifo;  // host -> UI
  choc::fifo::SingleReaderSingleWriterFIFO<OutEvent> mOutEventFifo;                   // UI  -> host
  std::atomic<bool> mEditorNeedsFullRefresh{false};
  std::vector<const Sample*> mInputChannelPointers;
  std::vector<Sample*> mOutputChannelPointers;

  // MIDI events for current block
  std::vector<MidiEvent> mMidiEvents;

  // Active channel counts per bus (updated from host each process call)
  std::vector<int> mActiveInputChannels;
  std::vector<int> mActiveOutputChannels;

  // Scratch buffers for missing channels
  std::vector<Sample> mSilenceBuffer;
  std::vector<Sample> mDiscardBuffer;

  // The DPI scale factor only affects sizing on Windows, whose plugin-GUI window
  // API uses physical pixels. macOS/Linux window APIs are logical (HiDPI handled
  // by the OS), so hosts leave the scale at 1.0 there and sizing stays 1:1.
  double dpiScale() const
  {
#if defined(_WIN32)
    return mEditorScale;
#else
    return 1.0;
#endif
  }

  // Editor state
  void* mEditorView = nullptr;
  const char* mEditorApi = nullptr;
  EditorSize mLogicalSize{};  // current editor size in logical pixels
  float mEditorScale = 1.0f;
};

}  // namespace mplug::clap
