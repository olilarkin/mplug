#pragma once

#include <mplug/mplug_automation.h>
#include <mplug/mplug_editor_host.h>
#include <mplug/mplug_midi.h>
#include <mplug/mplug_parameter_format.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>

#include <pluginterfaces/base/ibstream.h>
#include <pluginterfaces/gui/iplugview.h>
#include <pluginterfaces/gui/iplugviewcontentscalesupport.h>
#include <pluginterfaces/vst/ivstevents.h>
#include <pluginterfaces/vst/ivstmidicontrollers.h>
#include <pluginterfaces/vst/ivstparameterchanges.h>
#include <pluginterfaces/vst/vstspeaker.h>
#include <public.sdk/source/common/pluginview.h>
#include <public.sdk/source/vst/vstsinglecomponenteffect.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <type_traits>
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

// Helper to get channel count from speaker arrangement
inline int speakerArrangementToChannelCount(Steinberg::Vst::SpeakerArrangement arr)
{
  return static_cast<int>(Steinberg::Vst::SpeakerArr::getChannelCount(arr));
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

// Helper to convert a VST3 TChar (UTF-16) string to a null-terminated narrow string.
// Non-ASCII code units become '?', which is fine for parsing numeric parameter text.
template<std::size_t Size>
inline void copyTCharToString(const Steinberg::Vst::TChar* src, char (&dst)[Size])
{
  std::size_t i = 0;
  for (; i + 1 < Size && src[i] != 0; ++i)
  {
    dst[i] = src[i] < 0x80 ? static_cast<char>(src[i]) : '?';
  }
  dst[i] = '\0';
}

// Forward declaration
template<Plugin PluginType>
class Vst3Adapter;

// IPlugView implementation for MPlug plugins with editors
template<Plugin PluginType>
class Vst3PluginView : public Steinberg::CPluginView,
                       public Steinberg::IPlugViewContentScaleSupport
{
public:
  explicit Vst3PluginView(Vst3Adapter<PluginType>* adapter)
    : mAdapter(adapter)
  {
    mLogicalSize = defaultEditorSize<PluginType>();
    updateRectFromLogical();
  }

  ~Vst3PluginView() override
  {
    if (mEditorView)
    {
      mAdapter->getPlugin().destroyEditor();
      mEditorView = nullptr;
    }
  }

  // IPlugView
  Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString type) override
  {
#if defined(__APPLE__)
  #if TARGET_OS_IPHONE
    if (std::strcmp(type, Steinberg::kPlatformTypeUIView) == 0)
    {
      return Steinberg::kResultTrue;
    }
  #else
    if (std::strcmp(type, Steinberg::kPlatformTypeNSView) == 0)
    {
      return Steinberg::kResultTrue;
    }
  #endif
#elif defined(_WIN32)
    if (std::strcmp(type, Steinberg::kPlatformTypeHWND) == 0)
    {
      return Steinberg::kResultTrue;
    }
#elif defined(__linux__)
    if (std::strcmp(type, Steinberg::kPlatformTypeX11EmbedWindowID) == 0)
    {
      return Steinberg::kResultTrue;
    }
#endif
    return Steinberg::kResultFalse;
  }

  Steinberg::tresult PLUGIN_API attached(void* parent, Steinberg::FIDString type) override
  {
    WindowType windowType = WindowType::Unknown;

#if defined(__APPLE__)
  #if TARGET_OS_IPHONE
    if (std::strcmp(type, Steinberg::kPlatformTypeUIView) == 0)
    {
      windowType = WindowType::UIKit;
    }
  #else
    if (std::strcmp(type, Steinberg::kPlatformTypeNSView) == 0)
    {
      windowType = WindowType::Cocoa;
    }
  #endif
#elif defined(_WIN32)
    if (std::strcmp(type, Steinberg::kPlatformTypeHWND) == 0)
    {
      windowType = WindowType::Win32;
    }
#elif defined(__linux__)
    if (std::strcmp(type, Steinberg::kPlatformTypeX11EmbedWindowID) == 0)
    {
      windowType = WindowType::X11;
    }
#endif

    if (windowType == WindowType::Unknown)
    {
      return Steinberg::kResultFalse;
    }

    // Hand the plugin an upward channel to the host before the editor is built,
    // so it can record gestures and receive host-originated parameter updates.
    if constexpr (requires(PluginType& p) { p.setEditorHost(static_cast<mplug::EditorHost*>(nullptr)); })
    {
      mAdapter->getPlugin().setEditorHost(mAdapter->getEditorHost());
    }

    mEditorView = mAdapter->getPlugin().createEditor(parent, windowType);
    if (!mEditorView)
    {
      return Steinberg::kResultFalse;
    }

    // Fit the native child window to the current physical rect. This covers the
    // case where the host set the DPI scale factor after the plugin already sized
    // its window (or a plugin backend that sizes in logical pixels): getSize()
    // reports the scaled rect, so the child must match it.
    if constexpr (requires(PluginType& p) { p.onEditorResize(int{}, int{}); })
    {
      mAdapter->getPlugin().onEditorResize(rect.getWidth(), rect.getHeight());
    }

    return CPluginView::attached(parent, type);
  }

  Steinberg::tresult PLUGIN_API removed() override
  {
    if (mEditorView)
    {
      mAdapter->getPlugin().destroyEditor();
      mEditorView = nullptr;
    }
    return CPluginView::removed();
  }

  Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* newSize) override
  {
    if (!newSize)
    {
      return Steinberg::kResultFalse;
    }

    rect = *newSize;

    // The host reports the new size in physical pixels; remember the logical size
    // so it survives a later DPI-scale change.
    mLogicalSize.width = toLogicalPixels(rect.getWidth(), dpiScale());
    mLogicalSize.height = toLogicalPixels(rect.getHeight(), dpiScale());

    if constexpr (requires(PluginType& p) { p.onEditorResize(int{}, int{}); })
    {
      mAdapter->getPlugin().onEditorResize(rect.getWidth(), rect.getHeight());
    }

    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API canResize() override
  {
    return editorResizable<PluginType>() ? Steinberg::kResultTrue : Steinberg::kResultFalse;
  }

  Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* rectToCheck) override
  {
    if (!rectToCheck)
    {
      return Steinberg::kResultFalse;
    }

    // The host proposes a size in physical pixels; the plugin's constraints
    // (min/max/aspect) are declared in logical pixels — convert, clamp, convert back.
    int w = toLogicalPixels(rectToCheck->getWidth(), dpiScale());
    int h = toLogicalPixels(rectToCheck->getHeight(), dpiScale());
    applyEditorSizeConstraints(mAdapter->getPlugin(), w, h);
    rectToCheck->right = rectToCheck->left + toPhysicalPixels(w, dpiScale());
    rectToCheck->bottom = rectToCheck->top + toPhysicalPixels(h, dpiScale());

    return Steinberg::kResultOk;
  }

  // IPlugViewContentScaleSupport (Windows DPI)
  Steinberg::tresult PLUGIN_API setContentScaleFactor(ScaleFactor factor) override
  {
    if (factor <= 0.0f)
    {
      return Steinberg::kResultFalse;
    }

    mScaleFactor = factor;

    if constexpr (requires(PluginType& p) { p.setEditorScale(float{}); })
    {
      mAdapter->getPlugin().setEditorScale(factor);
    }

    // Recompute the physical rect for the new scale, keeping the logical size
    // fixed, and ask the host to resize the view to match. The host then drives
    // the round-trip back through onSize(), which re-fits the native child window.
    updateRectFromLogical();
    if (plugFrame)
    {
      plugFrame->resizeView(this, &rect);
    }

    return Steinberg::kResultOk;
  }

  // FUnknown
  Steinberg::tresult PLUGIN_API queryInterface(const Steinberg::TUID iid, void** obj) override
  {
    QUERY_INTERFACE(iid, obj, Steinberg::IPlugViewContentScaleSupport::iid,
                    Steinberg::IPlugViewContentScaleSupport)
    return CPluginView::queryInterface(iid, obj);
  }

  DELEGATE_REFCOUNT(CPluginView)

private:
  // The DPI scale factor is only meaningful on Windows, where the plugin-GUI
  // window API uses physical pixels. On macOS/Linux the window API is logical, so
  // sizing stays 1:1 regardless of any scale the host might report.
  double dpiScale() const
  {
#if defined(_WIN32)
    return mScaleFactor;
#else
    return 1.0;
#endif
  }

  void updateRectFromLogical()
  {
    rect.left = 0;
    rect.top = 0;
    rect.right = toPhysicalPixels(mLogicalSize.width, dpiScale());
    rect.bottom = toPhysicalPixels(mLogicalSize.height, dpiScale());
  }

  Vst3Adapter<PluginType>* mAdapter = nullptr;
  void* mEditorView = nullptr;
  ScaleFactor mScaleFactor = 1.0f;
  EditorSize mLogicalSize{};  // current editor size in logical pixels
};

template<Plugin PluginType>
class Vst3Adapter : public Steinberg::Vst::SingleComponentEffect, public mplug::EditorHost
{
  using Sample = SampleTypeOf<PluginType>;

public:
  Vst3Adapter()
  {
    MPLUG_RTSAN_INIT();

    // Initialize active channel counts to plugin defaults
    mActiveInputChannels.resize(PluginType::inputBusCount());
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      mActiveInputChannels[i] = PluginType::inputBusInfo(i).channelCount;
    }

    mActiveOutputChannels.resize(PluginType::outputBusCount());
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      mActiveOutputChannels[i] = PluginType::outputBusInfo(i).channelCount;
    }

    // Pre-allocate channel pointer arrays for maximum configuration
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);

    // Pre-size the host->UI parameter queue so process() never allocates.
    mEditorParamFifo.reset(mplug::kEditorParameterQueueCapacity);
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

    // Tell the host which ProcessContext fields makeTransportInfo() reads. Hosts
    // that honour IProcessContextRequirements may leave out anything not asked for.
    if constexpr (receivesTransport<PluginType>())
    {
      processContextRequirements.needTransportState()
        .needTempo()
        .needTimeSignature()
        .needProjectTimeMusic()
        .needBarPositionMusic()
        .needCycleMusic();
    }

    // Add audio buses from plugin definition
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      const auto busInfo = PluginType::inputBusInfo(i);
      Steinberg::Vst::String128 name;
      copyStringToTChar(busInfo.name, name);

      const auto arrangement = channelCountToSpeakerArrangement(busInfo.channelCount);
      const auto busType = busInfo.isSideChain() ? Steinberg::Vst::kAux
                           : (i == 0)            ? Steinberg::Vst::kMain
                                                 : Steinberg::Vst::kAux;
      const auto flags = busInfo.isOptional() ? 0 : Steinberg::Vst::BusInfo::kDefaultActive;

      addAudioInput(name, arrangement, busType, flags);
    }

    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      const auto busInfo = PluginType::outputBusInfo(i);
      Steinberg::Vst::String128 name;
      copyStringToTChar(busInfo.name, name);

      const auto arrangement = channelCountToSpeakerArrangement(busInfo.channelCount);
      const auto busType = (i == 0) ? Steinberg::Vst::kMain : Steinberg::Vst::kAux;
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
      const auto normalizedDefault = normalize(i, paramInfo.defaultValue);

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

      // Unit label (the host appends it to the value from getParamStringByValue)
      Steinberg::Vst::String128 units;
      copyStringToTChar(getUnitSuffix(paramInfo.unit), units);

      // Create parameter using RangeParameter for proper min/max conversion
      auto* param = new Steinberg::Vst::RangeParameter(
        title, static_cast<Steinberg::Vst::ParamID>(i), units, paramInfo.minValue, paramInfo.maxValue,
        paramInfo.defaultValue, stepCount, flags);
      // Consistent display precision (host appends the unit string above).
      param->setPrecision(displayPrecision(paramInfo.unit));
      param->setNormalized(normalizedDefault);
      parameters.addParameter(param);
    }

    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API terminate() override { return SingleComponentEffect::terminate(); }

  Steinberg::tresult PLUGIN_API getParamStringByValue(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue valueNormalized,
                                                      Steinberg::Vst::String128 string) override
  {
    auto* parameter = getParameterObject(tag);
    if (!parameter || tag >= PluginType::parameterCount())
    {
      return Steinberg::kResultFalse;
    }

    // The host draws the unit label itself, so only the value is formatted here.
    char buffer[128];
    const auto paramInfo = PluginType::parameterInfo(static_cast<std::size_t>(tag));
    if (formatParameterValue(paramInfo, parameter->toPlain(valueNormalized), buffer, UnitLabel::Omit) < 0)
    {
      return Steinberg::kResultFalse;
    }
    copyStringToTChar(buffer, string);
    return Steinberg::kResultTrue;
  }

  Steinberg::tresult PLUGIN_API getParamValueByString(Steinberg::Vst::ParamID tag, Steinberg::Vst::TChar* string,
                                                      Steinberg::Vst::ParamValue& valueNormalized) override
  {
    auto* parameter = getParameterObject(tag);
    if (!parameter || !string || tag >= PluginType::parameterCount())
    {
      return Steinberg::kResultFalse;
    }

    char text[128];
    copyTCharToString(string, text);

    double plainValue = 0.0;
    if (!parseAndClampParameterValue(text, PluginType::parameterInfo(static_cast<std::size_t>(tag)), plainValue))
    {
      return Steinberg::kResultFalse;
    }
    valueNormalized = parameter->toNormalized(plainValue);
    return Steinberg::kResultTrue;
  }

  //--- IEditController ---
  Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) override
  {
    if constexpr (hasEditor<PluginType>())
    {
      if (std::strcmp(name, Steinberg::Vst::ViewType::kEditor) == 0)
      {
        return new Vst3PluginView<PluginType>(this);
      }
    }
    return nullptr;
  }

  // Accessor for plugin (used by view)
  PluginType& getPlugin() { return mPlugin; }

  // EditorHost handed to the plugin's editor (this adapter implements it).
  mplug::EditorHost* getEditorHost() { return this; }

  //--- mplug::EditorHost (called on the UI/message thread) ---
  void beginParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount())
      beginEdit(static_cast<Steinberg::Vst::ParamID>(index));
  }

  void performParameterEdit(std::size_t index, double plainValue) override
  {
    if (index >= PluginType::parameterCount())
      return;

    // Update the plugin (so DSP follows immediately)...
    mPlugin.setParameterValue(index, plainValue);

    // ...and inform the host so its parameter view + automation track the edit.
    const auto normalized = normalize(index, plainValue);
    setParamNormalized(static_cast<Steinberg::Vst::ParamID>(index), normalized);
    performEdit(static_cast<Steinberg::Vst::ParamID>(index), normalized);
  }

  void endParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount())
      endEdit(static_cast<Steinberg::Vst::ParamID>(index));
  }

  bool popParameterChange(mplug::ParameterChange& out) override
  {
    return mEditorParamFifo.pop(out);
  }

  bool consumeFullRefresh() override { return mEditorNeedsFullRefresh.exchange(false); }

  //--- IComponent ---
  Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override
  {
    if (state)
    {
      // Allocate scratch buffers for silence/discard
      const auto maxSamples = static_cast<std::size_t>(processSetup.maxSamplesPerBlock);
      const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
      const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());

      mSilenceBuffer.resize(maxInputChannels * maxSamples, Sample{0});
      mDiscardBuffer.resize(maxOutputChannels * maxSamples, Sample{0});

      // Build pointers to silence buffer channels
      mSilenceChannelPointers.resize(maxInputChannels);
      for (std::size_t ch = 0; ch < maxInputChannels; ++ch)
      {
        mSilenceChannelPointers[ch] = mSilenceBuffer.data() + (ch * maxSamples);
      }

      // Build pointers to discard buffer channels
      mDiscardChannelPointers.resize(maxOutputChannels);
      for (std::size_t ch = 0; ch < maxOutputChannels; ++ch)
      {
        mDiscardChannelPointers[ch] = mDiscardBuffer.data() + (ch * maxSamples);
      }

      mAutomation.setSampleRate(processSetup.sampleRate);
      mPlugin.prepare(processSetup.sampleRate, static_cast<int>(processSetup.maxSamplesPerBlock));
    }
    else
    {
      mAutomation.clear();
      mPlugin.reset();
      mSilenceBuffer.clear();
      mDiscardBuffer.clear();
      mSilenceChannelPointers.clear();
      mDiscardChannelPointers.clear();
    }
    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs,
                                                   Steinberg::int32 numIns,
                                                   Steinberg::Vst::SpeakerArrangement* outputs,
                                                   Steinberg::int32 numOuts) override
  {
    // Validate input bus arrangements
    const auto pluginInputBusCount = static_cast<Steinberg::int32>(PluginType::inputBusCount());
    const auto pluginOutputBusCount = static_cast<Steinberg::int32>(PluginType::outputBusCount());

    // If host provides different number of buses, check if it's acceptable
    if (numIns > pluginInputBusCount || numOuts > pluginOutputBusCount)
    {
      return Steinberg::kResultFalse;
    }

    // Validate each input bus
    for (Steinberg::int32 i = 0; i < pluginInputBusCount; ++i)
    {
      const auto busInfo = PluginType::inputBusInfo(static_cast<std::size_t>(i));
      const int hostChannels =
        (i < numIns) ? speakerArrangementToChannelCount(inputs[i]) : 0;

      if (hostChannels == 0)
      {
        // Host wants bus inactive
        if (!busInfo.isOptional())
        {
          // Non-optional bus cannot be deactivated
          return Steinberg::kResultFalse;
        }
        // Optional bus can be inactive - OK
      }
      else if (busInfo.isFlexible())
      {
        // Flexible bus accepts any channel count from 1 to declared max
        if (hostChannels > busInfo.channelCount)
        {
          return Steinberg::kResultFalse;
        }
        // Accept any count <= max
      }
      else if (hostChannels != busInfo.channelCount)
      {
        // Fixed bus - channel count must match exactly
        return Steinberg::kResultFalse;
      }
    }

    // Validate each output bus
    for (Steinberg::int32 i = 0; i < pluginOutputBusCount; ++i)
    {
      const auto busInfo = PluginType::outputBusInfo(static_cast<std::size_t>(i));
      const int hostChannels =
        (i < numOuts) ? speakerArrangementToChannelCount(outputs[i]) : 0;

      if (hostChannels == 0)
      {
        // Host wants bus inactive
        if (!busInfo.isOptional())
        {
          // Non-optional bus cannot be deactivated
          return Steinberg::kResultFalse;
        }
        // Optional bus can be inactive - OK
      }
      else if (busInfo.isFlexible())
      {
        // Flexible bus accepts any channel count from 1 to declared max
        if (hostChannels > busInfo.channelCount)
        {
          return Steinberg::kResultFalse;
        }
        // Accept any count <= max
      }
      else if (hostChannels != busInfo.channelCount)
      {
        // Fixed bus - channel count must match exactly
        return Steinberg::kResultFalse;
      }
    }

    // All arrangements are valid - update active channel counts
    for (Steinberg::int32 i = 0; i < pluginInputBusCount; ++i)
    {
      mActiveInputChannels[static_cast<std::size_t>(i)] =
        (i < numIns) ? speakerArrangementToChannelCount(inputs[i]) : 0;
    }

    for (Steinberg::int32 i = 0; i < pluginOutputBusCount; ++i)
    {
      mActiveOutputChannels[static_cast<std::size_t>(i)] =
        (i < numOuts) ? speakerArrangementToChannelCount(outputs[i]) : 0;
    }

    // Let base class update its internal state
    return SingleComponentEffect::setBusArrangements(inputs, numIns, outputs, numOuts);
  }

  Steinberg::tresult PLUGIN_API getBusArrangement(Steinberg::Vst::BusDirection dir,
                                                  Steinberg::int32 index,
                                                  Steinberg::Vst::SpeakerArrangement& arr) override
  {
    if (dir == Steinberg::Vst::kInput)
    {
      if (index >= 0 && index < static_cast<Steinberg::int32>(mActiveInputChannels.size()))
      {
        arr = channelCountToSpeakerArrangement(mActiveInputChannels[static_cast<std::size_t>(index)]);
        return Steinberg::kResultOk;
      }
    }
    else
    {
      if (index >= 0 && index < static_cast<Steinberg::int32>(mActiveOutputChannels.size()))
      {
        arr = channelCountToSpeakerArrangement(mActiveOutputChannels[static_cast<std::size_t>(index)]);
        return Steinberg::kResultOk;
      }
    }
    return Steinberg::kResultFalse;
  }

  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override
  {
    if (!state)
    {
      return Steinberg::kResultFalse;
    }

    // Read entire stream into a buffer
    std::vector<uint8_t> blob;
    uint8_t buffer[4096];
    Steinberg::int32 bytesRead = 0;

    while (state->read(buffer, sizeof(buffer), &bytesRead) == Steinberg::kResultOk && bytesRead > 0)
    {
      blob.insert(blob.end(), buffer, buffer + bytesRead);
    }

    if (!mplug::deserializeState(mPlugin, blob.data(), blob.size()))
    {
      return Steinberg::kResultFalse;
    }

    // Sync VST3 normalized parameter values from plugin state
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      const auto value = mPlugin.getParameterValue(i);
      setParamNormalized(static_cast<Steinberg::Vst::ParamID>(i), normalize(i, value));
    }

    // Tell the editor (if open) to re-read every parameter after a bulk change.
    mEditorNeedsFullRefresh.store(true);

    return Steinberg::kResultOk;
  }

  Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override
  {
    if (!state)
    {
      return Steinberg::kResultFalse;
    }

    auto blob = mplug::serializeState(mPlugin);

    Steinberg::int32 bytesWritten = 0;
    if (state->write(blob.data(), static_cast<Steinberg::int32>(blob.size()), &bytesWritten) != Steinberg::kResultOk)
    {
      return Steinberg::kResultFalse;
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
    if constexpr (std::is_same_v<Sample, double>)
    {
      if (symbolicSampleSize == Steinberg::Vst::kSample64)
        return Steinberg::kResultOk;
    }
    else
    {
      if (symbolicSampleSize == Steinberg::Vst::kSample32)
        return Steinberg::kResultOk;
    }
    return Steinberg::kResultFalse;
  }

  Steinberg::uint32 PLUGIN_API getLatencySamples() override { return latency<PluginType>(); }

  // kNoTail is 0 and kInfiniteTail is the maximum uint32, matching tailSamples()
  Steinberg::uint32 PLUGIN_API getTailSamples() override { return tailSamples(mPlugin, processSetup.sampleRate); }

  Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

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

        // Queue every point. VST3 automation is linear between points, and the
        // first point is reached from the parameter's current value at the start
        // of the block, so each point is a ramp from the one before it (a step
        // when two share an offset). Each queue is in time order; the automation
        // processor merges the queues of different parameters.
        const auto index = static_cast<std::size_t>(paramId);
        const auto pointCount = queue->getPointCount();
        double lastPlainValue = 0.0;
        bool hasValue = false;
        uint32_t previousOffset = 0;
        for (Steinberg::int32 point = 0; point < pointCount; ++point)
        {
          Steinberg::int32 sampleOffset = 0;
          Steinberg::Vst::ParamValue value = 0.0;
          if (queue->getPoint(point, sampleOffset, value) == Steinberg::kResultOk)
          {
            // Convert from normalized [0,1] to plain value
            lastPlainValue = denormalize(index, value);
            hasValue = true;
            const auto offset = std::max(previousOffset, static_cast<uint32_t>(std::max<Steinberg::int32>(sampleOffset, 0)));
            mAutomation.addEvent(previousOffset, index, lastPlainValue, offset - previousOffset);
            previousOffset = offset;
          }
        }

        // Forward the block's final value to the editor (lock-free; sole writer is this audio thread).
        if (hasValue)
        {
          mEditorParamFifo.push({index, lastPlainValue});
        }
      }
    }

    // Handle empty buffer case (a parameter flush): apply the changes now
    if (data.numSamples == 0)
    {
      mAutomation.applyPendingEvents();
      return Steinberg::kResultOk;
    }

    // Build input buffer view
    // For fixed buses: provide silence for missing channels (plugin sees declared count)
    // For flexible buses: pass actual host channel count (plugin adapts)
    std::size_t inputChannelIndex = 0;
    std::size_t silenceIndex = 0;

    for (std::size_t busIdx = 0; busIdx < PluginType::inputBusCount(); ++busIdx)
    {
      const auto busInfo = PluginType::inputBusInfo(busIdx);
      const auto activeBusChannels = static_cast<std::size_t>(mActiveInputChannels[busIdx]);

      // Flexible buses pass actual channel count; fixed buses pass declared count
      const auto channelsToProvide = busInfo.isFlexible()
                                       ? activeBusChannels
                                       : static_cast<std::size_t>(busInfo.channelCount);

      for (std::size_t ch = 0; ch < channelsToProvide; ++ch)
      {
        if (ch < activeBusChannels && busIdx < static_cast<std::size_t>(data.numInputs) &&
            ch < static_cast<std::size_t>(data.inputs[busIdx].numChannels))
        {
          // Use host-provided buffer (64-bit or 32-bit depending on Sample type)
          if constexpr (std::is_same_v<Sample, double>)
            mInputChannelPointers[inputChannelIndex] = data.inputs[busIdx].channelBuffers64[ch];
          else
            mInputChannelPointers[inputChannelIndex] = data.inputs[busIdx].channelBuffers32[ch];
        }
        else
        {
          // Use silence buffer for inactive/missing channels (only for fixed buses)
          mInputChannelPointers[inputChannelIndex] = mSilenceChannelPointers[silenceIndex];
        }
        ++inputChannelIndex;
        ++silenceIndex;
      }

      // For fixed buses, advance silence index past remaining declared channels
      if (!busInfo.isFlexible())
      {
        silenceIndex = inputChannelIndex;
      }
    }

    const auto actualInputChannels = inputChannelIndex;

    // Build output buffer view
    std::size_t outputChannelIndex = 0;
    std::size_t discardIndex = 0;

    for (std::size_t busIdx = 0; busIdx < PluginType::outputBusCount(); ++busIdx)
    {
      const auto busInfo = PluginType::outputBusInfo(busIdx);
      const auto activeBusChannels = static_cast<std::size_t>(mActiveOutputChannels[busIdx]);

      // Flexible buses pass actual channel count; fixed buses pass declared count
      const auto channelsToProvide = busInfo.isFlexible()
                                       ? activeBusChannels
                                       : static_cast<std::size_t>(busInfo.channelCount);

      for (std::size_t ch = 0; ch < channelsToProvide; ++ch)
      {
        if (ch < activeBusChannels && busIdx < static_cast<std::size_t>(data.numOutputs) &&
            ch < static_cast<std::size_t>(data.outputs[busIdx].numChannels))
        {
          // Use host-provided buffer (64-bit or 32-bit depending on Sample type)
          if constexpr (std::is_same_v<Sample, double>)
            mOutputChannelPointers[outputChannelIndex] = data.outputs[busIdx].channelBuffers64[ch];
          else
            mOutputChannelPointers[outputChannelIndex] = data.outputs[busIdx].channelBuffers32[ch];
        }
        else
        {
          // Use discard buffer for inactive/missing channels (only for fixed buses)
          mOutputChannelPointers[outputChannelIndex] = mDiscardChannelPointers[discardIndex];
        }
        ++outputChannelIndex;
        ++discardIndex;
      }

      // For fixed buses, advance discard index past remaining declared channels
      if (!busInfo.isFlexible())
      {
        discardIndex = outputChannelIndex;
      }
    }

    const auto actualOutputChannels = outputChannelIndex;

    // Create choc buffer views with actual channel counts
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const Sample* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(actualInputChannels),
      static_cast<choc::buffer::FrameCount>(data.numSamples));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(), static_cast<choc::buffer::ChannelCount>(actualOutputChannels),
      static_cast<choc::buffer::FrameCount>(data.numSamples));

    // Process MIDI events from input event list
    mMidiEvents.clear();

    if constexpr (processesMidi<PluginType>())
    {
      if (data.inputEvents)
      {
        const auto eventCount = data.inputEvents->getEventCount();
        for (Steinberg::int32 i = 0; i < eventCount; ++i)
        {
          Steinberg::Vst::Event event;
          if (data.inputEvents->getEvent(i, event) == Steinberg::kResultOk)
          {
            switch (event.type)
            {
              case Steinberg::Vst::Event::kNoteOnEvent:
                mMidiEvents.push_back(MidiEvent::noteOn(
                    static_cast<uint8_t>(event.noteOn.channel),
                    static_cast<uint8_t>(event.noteOn.pitch),
                    event.noteOn.velocity,
                    static_cast<int32_t>(event.sampleOffset)));
                break;
              case Steinberg::Vst::Event::kNoteOffEvent:
                mMidiEvents.push_back(MidiEvent::noteOff(
                    static_cast<uint8_t>(event.noteOff.channel),
                    static_cast<uint8_t>(event.noteOff.pitch),
                    event.noteOff.velocity,
                    static_cast<int32_t>(event.sampleOffset)));
                break;
              case Steinberg::Vst::Event::kPolyPressureEvent:
              {
                MidiEvent aftertouchEvent;
                aftertouchEvent.type = MidiEvent::Type::Aftertouch;
                aftertouchEvent.sampleOffset = static_cast<int32_t>(event.sampleOffset);
                aftertouchEvent.aftertouch.channel = static_cast<uint8_t>(event.polyPressure.channel);
                aftertouchEvent.aftertouch.note = static_cast<uint8_t>(event.polyPressure.pitch);
                aftertouchEvent.aftertouch.pressure = event.polyPressure.pressure;
                mMidiEvents.push_back(aftertouchEvent);
                break;
              }
              default:
                break;
            }
          }
        }
      }
    }

    // Hand the host transport (tempo, play state, song position) to the plugin
    if constexpr (receivesTransport<PluginType>())
    {
      mAutomation.setTransport(makeTransportInfo(data.processContext));
    }

    // Process audio with MIDI events, applying parameter changes at their offsets
    mAutomation.process(inputView, outputView, MidiEventsView{mMidiEvents});

    // Send the plugin's generated MIDI to the host. Notes and poly pressure have
    // dedicated VST3 events; controllers, pitch bend and channel pressure go out
    // as legacy MIDI CC events.
    if constexpr (generatesMidi<PluginType>())
    {
      if (data.outputEvents)
      {
        const auto frameCount = static_cast<uint32_t>(std::max<Steinberg::int32>(data.numSamples, 0));

        for (const auto& midiEvent : mAutomation.midiOutput())
        {
          const auto bytes = toMidiBytes(midiEvent);

          Steinberg::Vst::Event event = {};
          event.busIndex = 0;
          event.sampleOffset = static_cast<Steinberg::int32>(clampSampleOffset(midiEvent.sampleOffset, frameCount));

          switch (midiEvent.type)
          {
            case MidiEvent::Type::NoteOn:
              event.type = Steinberg::Vst::Event::kNoteOnEvent;
              event.noteOn.channel = static_cast<Steinberg::int16>(midiEvent.note.channel & 0x0F);
              event.noteOn.pitch = static_cast<Steinberg::int16>(midiEvent.note.note & 0x7F);
              event.noteOn.velocity = midiEvent.note.velocity;
              event.noteOn.noteId = -1;
              break;

            case MidiEvent::Type::NoteOff:
              event.type = Steinberg::Vst::Event::kNoteOffEvent;
              event.noteOff.channel = static_cast<Steinberg::int16>(midiEvent.note.channel & 0x0F);
              event.noteOff.pitch = static_cast<Steinberg::int16>(midiEvent.note.note & 0x7F);
              event.noteOff.velocity = midiEvent.note.velocity;
              event.noteOff.noteId = -1;
              break;

            case MidiEvent::Type::Aftertouch:
              event.type = Steinberg::Vst::Event::kPolyPressureEvent;
              event.polyPressure.channel = static_cast<Steinberg::int16>(midiEvent.aftertouch.channel & 0x0F);
              event.polyPressure.pitch = static_cast<Steinberg::int16>(midiEvent.aftertouch.note & 0x7F);
              event.polyPressure.pressure = midiEvent.aftertouch.pressure;
              event.polyPressure.noteId = -1;
              break;

            case MidiEvent::Type::ControlChange:
              event.type = Steinberg::Vst::Event::kLegacyMIDICCOutEvent;
              event.midiCCOut.controlNumber = bytes.data[1];
              event.midiCCOut.channel = static_cast<Steinberg::int8>(bytes.data[0] & 0x0F);
              event.midiCCOut.value = static_cast<Steinberg::int8>(bytes.data[2]);
              break;

            case MidiEvent::Type::PitchBend:
              event.type = Steinberg::Vst::Event::kLegacyMIDICCOutEvent;
              event.midiCCOut.controlNumber = Steinberg::Vst::kPitchBend;
              event.midiCCOut.channel = static_cast<Steinberg::int8>(bytes.data[0] & 0x0F);
              event.midiCCOut.value = static_cast<Steinberg::int8>(bytes.data[1]);   // LSB
              event.midiCCOut.value2 = static_cast<Steinberg::int8>(bytes.data[2]);  // MSB
              break;

            case MidiEvent::Type::ChannelPressure:
              event.type = Steinberg::Vst::Event::kLegacyMIDICCOutEvent;
              event.midiCCOut.controlNumber = Steinberg::Vst::kAfterTouch;
              event.midiCCOut.channel = static_cast<Steinberg::int8>(bytes.data[0] & 0x0F);
              event.midiCCOut.value = static_cast<Steinberg::int8>(bytes.data[1]);
              break;
          }

          data.outputEvents->addEvent(event);
        }
      }
    }

    return Steinberg::kResultOk;
  }

private:
  // Convert the host's ProcessContext (null when the host has no timeline) to
  // mplug's format-neutral TransportInfo. Real-time safe.
  static TransportInfo makeTransportInfo(const Steinberg::Vst::ProcessContext* context) noexcept
  {
    using Context = Steinberg::Vst::ProcessContext;

    TransportInfo info;

    if (context == nullptr)
    {
      return info;
    }

    const auto state = context->state;

    info.isPlaying = (state & Context::kPlaying) != 0;
    info.isRecording = (state & Context::kRecording) != 0;
    info.isLooping = (state & Context::kCycleActive) != 0;

    // projectTimeSamples and sampleRate are always valid
    info.positionSamples = static_cast<int64_t>(context->projectTimeSamples);
    if (context->sampleRate > 0.0)
    {
      info.positionSeconds = static_cast<double>(context->projectTimeSamples) / context->sampleRate;
    }

    if (state & Context::kTempoValid)
    {
      info.tempo = context->tempo;
    }

    if (state & Context::kTimeSigValid)
    {
      info.timeSignature = TimeSignature{static_cast<int>(context->timeSigNumerator), static_cast<int>(context->timeSigDenominator)};
    }

    if (state & Context::kProjectTimeMusicValid)
    {
      info.positionBeats = context->projectTimeMusic;
    }

    if (state & Context::kBarPositionValid)
    {
      info.barStartBeats = context->barPositionMusic;
    }

    if (state & Context::kCycleValid)
    {
      info.loopStartBeats = context->cycleStartMusic;
      info.loopEndBeats = context->cycleEndMusic;
    }

    return info;
  }

  // Normalized [0,1] <-> plain conversion for a parameter index. Single source
  // of truth, reused by initialize/process/setState and the EditorHost.
  static double normalize(std::size_t index, double plainValue)
  {
    const auto info = PluginType::parameterInfo(index);
    return (plainValue - info.minValue) / (info.maxValue - info.minValue);
  }

  static double denormalize(std::size_t index, double normalizedValue)
  {
    const auto info = PluginType::parameterInfo(index);
    return info.minValue + normalizedValue * (info.maxValue - info.minValue);
  }

  PluginType mPlugin;
  AutomationProcessor<PluginType> mAutomation{mPlugin};  // Applies parameter changes at their sample offsets

  // host -> UI parameter sync. Producer is the audio thread (process()); the
  // sole consumer is the editor's UI-thread poll timer. setState only sets the
  // refresh flag (never writes the FIFO) so the single-writer invariant holds.
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::ParameterChange> mEditorParamFifo;
  std::atomic<bool> mEditorNeedsFullRefresh{false};

  // Negotiated active channel counts per bus
  std::vector<int> mActiveInputChannels;
  std::vector<int> mActiveOutputChannels;

  // MIDI events for current block
  std::vector<MidiEvent> mMidiEvents;

  // Channel pointer arrays for building buffer views
  std::vector<const Sample*> mInputChannelPointers;
  std::vector<Sample*> mOutputChannelPointers;

  // Scratch buffers for missing channels
  std::vector<Sample> mSilenceBuffer;   // Silence for missing input channels
  std::vector<Sample> mDiscardBuffer;   // Discard target for missing output channels
  std::vector<const Sample*> mSilenceChannelPointers;
  std::vector<Sample*> mDiscardChannelPointers;
};

}  // namespace mplug::vst3
