#pragma once

// MPlug Faust Plugin Template Implementation
//
// This file contains the implementation of the FaustPlugin template class.
// Include this after mplug_faust.h in your plugin implementation.

#include <mplug/mplug_faust.h>

#include "mplug_faust_interpreter.h"
#include "mplug_faust_poly.h"
#include "mplug_faust_ui.h"

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>
#include <choc/gui/choc_WebView.h>
#include <choc/platform/choc_FileWatcher.h>
#include <faust/dsp/dsp.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <sstream>

namespace mplug::faust
{

// Platform-specific editor helpers (implemented in mplug_faust_editor_mac.mm / _win.cpp)
#if defined(__APPLE__) || defined(_WIN32)
void addWebViewToParent(void* webViewHandle, void* parentViewHandle, int width, int height);
void removeWebViewFromParent(void* webViewHandle);
void resizeWebView(void* webViewHandle, int width, int height);

// AUv2-specific: Create a standalone helper view containing the WebView
// The helper view notifies via callback when removed from the view hierarchy (for cleanup)
void* createWebViewHelper(void* webViewHandle, int width, int height,
                          void (*destroyCallback)(void*), void* callbackContext);
void releaseWebViewHelper(void* helperHandle);
#endif

// MIDI event queue capacity for UI -> audio thread
constexpr std::size_t kMidiEventQueueCapacity = 256;

// Maximum block size for Faust poly-dsp processing (matches MIX_BUFFER_SIZE in poly-dsp.h)
constexpr int kMaxFaustBlockSize = 4096;

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
struct FaustPlugin<MaxParameters, InputChannels, OutputChannels>::Impl
{
  FaustInterpreter interpreter;
  std::unique_ptr<dsp> dspInstance;
  std::unique_ptr<choc::file::Watcher> fileWatcher;

  // Polyphony support
  std::unique_ptr<PolyDSPWrapper> polyDSP;
  int voiceCount = 0;
  bool isPolyphonic = false;

  // MIDI event queue for UI -> audio thread
  choc::fifo::SingleReaderSingleWriterFIFO<MidiEvent> midiEventQueue;

  // Parameter storage (atomic for thread-safe access)
  std::array<std::atomic<double>, MaxParameters> parameterValues;

  // Zone storage (local copies for the audio thread)
  std::array<float, MaxParameters> zoneStorage;

  // Pointers to Faust's zones (set when DSP is loaded)
  std::array<float*, MaxParameters> zones;

  std::size_t activeParameterCount = 0;
  std::string dspFilePath;
  std::string lastError;
  std::string dspName;
  double sampleRate = 44100.0;
  int maxBlockSize = 512;
  bool hotReloadEnabled = true;
  bool dspLoaded = false;

  ReloadCallback reloadCallback;
  std::vector<std::string> libraryPaths;

  // Audio buffer pointers for Faust
  std::vector<float*> inputPointers;
  std::vector<float*> outputPointers;

  // Mutex for DSP swapping (only used during reload, not in process)
  std::mutex dspMutex;

  // Editor WebView
  std::unique_ptr<choc::ui::WebView> webView;
  void* editorParentView = nullptr;
  void* helperView = nullptr;  // For AUv2: standalone view returned to host

  Impl()
  {
    // Initialize all parameter values to 0
    for (auto& val : parameterValues)
    {
      val.store(0.0, std::memory_order_relaxed);
    }

    // Initialize zones to nullptr
    zones.fill(nullptr);
    zoneStorage.fill(0.0f);

    // Initialize MIDI event queue
    midiEventQueue.reset(kMidiEventQueueCapacity);
  }
};

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
FaustPlugin<MaxParameters, InputChannels, OutputChannels>::FaustPlugin()
    : mImpl(std::make_unique<Impl>())
{
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
FaustPlugin<MaxParameters, InputChannels, OutputChannels>::~FaustPlugin() = default;

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
FaustPlugin<MaxParameters, InputChannels, OutputChannels>::FaustPlugin(FaustPlugin&&) noexcept = default;

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
FaustPlugin<MaxParameters, InputChannels, OutputChannels>& FaustPlugin<MaxParameters, InputChannels, OutputChannels>::operator=(FaustPlugin&&) noexcept = default;

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
ParameterInfo FaustPlugin<MaxParameters, InputChannels, OutputChannels>::parameterInfo(std::size_t index)
{
  if (index < sActiveParameterCount)
  {
    return sParameterInfos[index];
  }

  // Return hidden parameter for unused slots
  // Use static storage for placeholder names since ParameterInfo uses string_view
  static std::array<std::string, MaxParameters> sPlaceholderNames = []()
  {
    std::array<std::string, MaxParameters> names;
    for (std::size_t i = 0; i < MaxParameters; ++i)
    {
      names[i] = "Reserved " + std::to_string(i);
    }
    return names;
  }();

  return ParameterInfo{
      .name = sPlaceholderNames[index],
      .shortName = sPlaceholderNames[index],
      .minValue = 0.0,
      .maxValue = 1.0,
      .defaultValue = 0.0,
      .flags = ParameterFlags::Hidden,
      .unit = ParameterUnit::Generic};
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::prepare(double sampleRate, int maxBlockSize)
{
  mImpl->sampleRate = sampleRate;
  mImpl->maxBlockSize = maxBlockSize;

  if (mImpl->isPolyphonic && mImpl->polyDSP)
  {
    mImpl->polyDSP->init(static_cast<int>(sampleRate));
  }
  else if (mImpl->dspInstance)
  {
    mImpl->dspInstance->init(static_cast<int>(sampleRate));
  }

  // Resize buffer pointers
  mImpl->inputPointers.resize(InputChannels);
  mImpl->outputPointers.resize(OutputChannels);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::reset()
{
  if (mImpl->isPolyphonic && mImpl->polyDSP)
  {
    mImpl->polyDSP->instanceClear();
    mImpl->polyDSP->allNotesOff(true);  // Hard reset all voices
  }
  else if (mImpl->dspInstance)
  {
    mImpl->dspInstance->instanceClear();
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::process(AudioInputsView inputs, AudioOutputsView outputs) noexcept
{
  // Process with empty MIDI events
  process(inputs, outputs, MidiEventsView{});
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::process(AudioInputsView inputs, AudioOutputsView outputs, MidiEventsView midiEvents) noexcept
{
  const bool hasPolyDSP = mImpl->isPolyphonic && mImpl->polyDSP;
  const bool hasMonoDSP = mImpl->dspInstance != nullptr;

  if (!hasPolyDSP && !hasMonoDSP)
  {
    // No DSP loaded - output silence
    outputs.clear();
    return;
  }

  // Sync parameters from atomics to zone storage
  syncParametersToZones();

  const auto numFrames = static_cast<int>(outputs.getNumFrames());
  const auto numInputChannels = std::min(inputs.getNumChannels(), static_cast<choc::buffer::ChannelCount>(InputChannels));
  const auto numOutputChannels = std::min(outputs.getNumChannels(), static_cast<choc::buffer::ChannelCount>(OutputChannels));

  // Set up input pointers
  for (std::size_t ch = 0; ch < numInputChannels; ++ch)
  {
    mImpl->inputPointers[ch] = const_cast<float*>(inputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data);
  }

  // Fill remaining input channels with nullptr (Faust will treat as silence)
  for (std::size_t ch = numInputChannels; ch < InputChannels; ++ch)
  {
    mImpl->inputPointers[ch] = nullptr;
  }

  // Set up output pointers
  for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
  {
    mImpl->outputPointers[ch] = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
  }

  if (hasPolyDSP)
  {
    // Process queued MIDI events from UI thread
    MidiEvent queuedEvent;
    while (mImpl->midiEventQueue.pop(queuedEvent))
    {
      switch (queuedEvent.type)
      {
        case MidiEvent::Type::NoteOn:
          mImpl->polyDSP->keyOn(queuedEvent.note.channel, queuedEvent.note.note,
                                floatToMidiVelocity(queuedEvent.note.velocity));
          break;
        case MidiEvent::Type::NoteOff:
          mImpl->polyDSP->keyOff(queuedEvent.note.channel, queuedEvent.note.note,
                                 floatToMidiVelocity(queuedEvent.note.velocity));
          break;
        case MidiEvent::Type::ControlChange:
          mImpl->polyDSP->ctrlChange(queuedEvent.control.channel, queuedEvent.control.controller,
                                     static_cast<int>(queuedEvent.control.value * 127.0f));
          break;
        case MidiEvent::Type::PitchBend:
          mImpl->polyDSP->pitchWheel(queuedEvent.pitchBend.channel,
                                     normalizedPitchBendToMidi(queuedEvent.pitchBend.value));
          break;
        case MidiEvent::Type::Aftertouch:
          mImpl->polyDSP->keyPress(queuedEvent.aftertouch.channel, queuedEvent.aftertouch.note,
                                   static_cast<int>(queuedEvent.aftertouch.pressure * 127.0f));
          break;
        case MidiEvent::Type::ChannelPressure:
          mImpl->polyDSP->chanPress(queuedEvent.channelPressure.channel,
                                    static_cast<int>(queuedEvent.channelPressure.pressure * 127.0f));
          break;
      }
    }

    // Process MIDI events from host
    for (const auto& event : midiEvents)
    {
      switch (event.type)
      {
        case MidiEvent::Type::NoteOn:
          mImpl->polyDSP->keyOn(event.note.channel, event.note.note,
                                floatToMidiVelocity(event.note.velocity));
          break;
        case MidiEvent::Type::NoteOff:
          mImpl->polyDSP->keyOff(event.note.channel, event.note.note,
                                 floatToMidiVelocity(event.note.velocity));
          break;
        case MidiEvent::Type::ControlChange:
          mImpl->polyDSP->ctrlChange(event.control.channel, event.control.controller,
                                     static_cast<int>(event.control.value * 127.0f));
          break;
        case MidiEvent::Type::PitchBend:
          mImpl->polyDSP->pitchWheel(event.pitchBend.channel,
                                     normalizedPitchBendToMidi(event.pitchBend.value));
          break;
        case MidiEvent::Type::Aftertouch:
          mImpl->polyDSP->keyPress(event.aftertouch.channel, event.aftertouch.note,
                                   static_cast<int>(event.aftertouch.pressure * 127.0f));
          break;
        case MidiEvent::Type::ChannelPressure:
          mImpl->polyDSP->chanPress(event.channelPressure.channel,
                                    static_cast<int>(event.channelPressure.pressure * 127.0f));
          break;
      }
    }

    // Process audio with polyphonic DSP in chunks (Faust poly-dsp has MIX_BUFFER_SIZE limit)
    int framesRemaining = numFrames;
    int frameOffset = 0;

    while (framesRemaining > 0)
    {
      const int chunkSize = std::min(framesRemaining, kMaxFaustBlockSize);

      // Adjust pointers for this chunk
      for (std::size_t ch = 0; ch < numInputChannels; ++ch)
      {
        mImpl->inputPointers[ch] = const_cast<float*>(inputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data) + frameOffset;
      }
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
      {
        mImpl->outputPointers[ch] = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data + frameOffset;
      }

      mImpl->polyDSP->compute(chunkSize, mImpl->inputPointers.data(), mImpl->outputPointers.data());

      frameOffset += chunkSize;
      framesRemaining -= chunkSize;
    }
  }
  else
  {
    // Process audio with monophonic DSP
    mImpl->dspInstance->compute(numFrames, mImpl->inputPointers.data(), mImpl->outputPointers.data());
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
double FaustPlugin<MaxParameters, InputChannels, OutputChannels>::getParameterValue(std::size_t index) const
{
  if (index < MaxParameters)
  {
    return mImpl->parameterValues[index].load(std::memory_order_relaxed);
  }
  return 0.0;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::setParameterValue(std::size_t index, double value)
{
  if (index < MaxParameters)
  {
    mImpl->parameterValues[index].store(value, std::memory_order_relaxed);
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
bool FaustPlugin<MaxParameters, InputChannels, OutputChannels>::loadDSP(const char* dspFilePath, const std::vector<std::string>& libraryPaths)
{
  mImpl->dspFilePath = dspFilePath;
  mImpl->libraryPaths = libraryPaths;

  // Compile DSP
  auto result = mImpl->interpreter.compileFromFile(dspFilePath, libraryPaths);
  if (! result.success)
  {
    mImpl->lastError = result.errorMessage;
    mImpl->dspLoaded = false;
    return false;
  }

  // Create DSP instance
  auto newDsp = std::unique_ptr<dsp>(mImpl->interpreter.createInstance());
  if (! newDsp)
  {
    mImpl->lastError = "Failed to create DSP instance";
    mImpl->dspLoaded = false;
    return false;
  }

  // Extract metadata to check for polyphony
  PolyMetaExtractor polyMeta;
  newDsp->metadata(&polyMeta);

  MPlugFaustMeta meta;
  newDsp->metadata(&meta);
  mImpl->dspName = meta.getName();
  if (mImpl->dspName.empty())
  {
    mImpl->dspName = result.name;
  }

  // Check if DSP is polyphonic
  std::unique_ptr<PolyDSPWrapper> newPolyDsp;
  dsp* dspForUI = nullptr;

  if (polyMeta.isPolyphonic())
  {
    // Create polyphonic wrapper
    int voiceCount = polyMeta.getVoiceCount();
    if (voiceCount <= 0)
    {
      voiceCount = kDefaultVoiceCount;  // Default to 8 voices
    }

    // PolyDSPWrapper takes ownership of newDsp
    newPolyDsp = std::make_unique<PolyDSPWrapper>(newDsp.release(), voiceCount);
    newPolyDsp->init(static_cast<int>(mImpl->sampleRate));
    dspForUI = newPolyDsp->getPolyDsp();
    mImpl->voiceCount = voiceCount;
    mImpl->isPolyphonic = true;
  }
  else
  {
    // Monophonic DSP
    newDsp->init(static_cast<int>(mImpl->sampleRate));
    dspForUI = newDsp.get();
    mImpl->voiceCount = 0;
    mImpl->isPolyphonic = false;
  }

  // Extract parameters from the DSP (poly or mono)
  MPlugFaustUI ui;
  dspForUI->buildUserInterface(&ui);

  // Update parameter mappings
  const auto& params = ui.getParameters();
  mImpl->activeParameterCount = std::min(params.size(), MaxParameters);
  sActiveParameterCount = mImpl->activeParameterCount;

  for (std::size_t i = 0; i < mImpl->activeParameterCount; ++i)
  {
    sParameterMappings[i] = params[i];
    mImpl->zones[i] = params[i].zone;
    mImpl->zoneStorage[i] = static_cast<float>(params[i].init);
    mImpl->parameterValues[i].store(params[i].init, std::memory_order_relaxed);
  }

  // Clear remaining zones
  for (std::size_t i = mImpl->activeParameterCount; i < MaxParameters; ++i)
  {
    mImpl->zones[i] = nullptr;
    sParameterMappings[i] = ParameterMapping{};
  }

  // Update parameter infos
  updateParameterInfos();

  // Swap in new DSP
  {
    std::lock_guard<std::mutex> lock(mImpl->dspMutex);
    if (mImpl->isPolyphonic)
    {
      mImpl->polyDSP = std::move(newPolyDsp);
      mImpl->dspInstance.reset();
    }
    else
    {
      mImpl->dspInstance = std::move(newDsp);
      mImpl->polyDSP.reset();
    }
  }

  mImpl->dspLoaded = true;
  mImpl->lastError.clear();

  // Set up file watcher for hot reload
  if (mImpl->hotReloadEnabled)
  {
    mImpl->fileWatcher = std::make_unique<choc::file::Watcher>(
        dspFilePath,
        [this](const choc::file::Watcher::Event& event)
        {
          if (event.eventType == choc::file::Watcher::EventType::modified)
          {
            // Reload DSP
            loadDSP(mImpl->dspFilePath.c_str(), mImpl->libraryPaths);

            // Call reload callback if set
            if (mImpl->reloadCallback)
            {
              mImpl->reloadCallback();
            }
          }
        });
  }

  // Notify derived class
  onDSPLoaded();

  return true;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
bool FaustPlugin<MaxParameters, InputChannels, OutputChannels>::loadDSPFromString(const char* name, const char* dspCode, const std::vector<std::string>& libraryPaths)
{
  mImpl->dspFilePath.clear();  // No file = no hot reload
  mImpl->libraryPaths = libraryPaths;

  // Compile DSP
  auto result = mImpl->interpreter.compileFromString(name, dspCode, libraryPaths);
  if (! result.success)
  {
    mImpl->lastError = result.errorMessage;
    mImpl->dspLoaded = false;
    return false;
  }

  // Create DSP instance
  auto newDsp = std::unique_ptr<dsp>(mImpl->interpreter.createInstance());
  if (! newDsp)
  {
    mImpl->lastError = "Failed to create DSP instance";
    mImpl->dspLoaded = false;
    return false;
  }

  // Extract metadata to check for polyphony
  PolyMetaExtractor polyMeta;
  newDsp->metadata(&polyMeta);

  MPlugFaustMeta meta;
  newDsp->metadata(&meta);
  mImpl->dspName = meta.getName();
  if (mImpl->dspName.empty())
  {
    mImpl->dspName = name;
  }

  // Check if DSP is polyphonic
  std::unique_ptr<PolyDSPWrapper> newPolyDsp;
  dsp* dspForUI = nullptr;

  if (polyMeta.isPolyphonic())
  {
    // Create polyphonic wrapper
    int voiceCount = polyMeta.getVoiceCount();
    if (voiceCount <= 0)
    {
      voiceCount = kDefaultVoiceCount;  // Default to 8 voices
    }

    // PolyDSPWrapper takes ownership of newDsp
    newPolyDsp = std::make_unique<PolyDSPWrapper>(newDsp.release(), voiceCount);
    newPolyDsp->init(static_cast<int>(mImpl->sampleRate));
    dspForUI = newPolyDsp->getPolyDsp();
    mImpl->voiceCount = voiceCount;
    mImpl->isPolyphonic = true;
  }
  else
  {
    // Monophonic DSP
    newDsp->init(static_cast<int>(mImpl->sampleRate));
    dspForUI = newDsp.get();
    mImpl->voiceCount = 0;
    mImpl->isPolyphonic = false;
  }

  // Extract parameters from the DSP (poly or mono)
  MPlugFaustUI ui;
  dspForUI->buildUserInterface(&ui);

  // Update parameter mappings
  const auto& params = ui.getParameters();
  mImpl->activeParameterCount = std::min(params.size(), MaxParameters);
  sActiveParameterCount = mImpl->activeParameterCount;

  for (std::size_t i = 0; i < mImpl->activeParameterCount; ++i)
  {
    sParameterMappings[i] = params[i];
    mImpl->zones[i] = params[i].zone;
    mImpl->zoneStorage[i] = static_cast<float>(params[i].init);
    mImpl->parameterValues[i].store(params[i].init, std::memory_order_relaxed);
  }

  // Clear remaining zones
  for (std::size_t i = mImpl->activeParameterCount; i < MaxParameters; ++i)
  {
    mImpl->zones[i] = nullptr;
    sParameterMappings[i] = ParameterMapping{};
  }

  // Update parameter infos
  updateParameterInfos();

  // Swap in new DSP
  {
    std::lock_guard<std::mutex> lock(mImpl->dspMutex);
    if (mImpl->isPolyphonic)
    {
      mImpl->polyDSP = std::move(newPolyDsp);
      mImpl->dspInstance.reset();
    }
    else
    {
      mImpl->dspInstance = std::move(newDsp);
      mImpl->polyDSP.reset();
    }
  }

  mImpl->dspLoaded = true;
  mImpl->lastError.clear();

  // No file watcher for string-based DSP

  // Notify derived class
  onDSPLoaded();

  return true;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::setHotReloadEnabled(bool enabled)
{
  mImpl->hotReloadEnabled = enabled;

  if (! enabled)
  {
    mImpl->fileWatcher.reset();
  }
  else if (! mImpl->dspFilePath.empty() && mImpl->dspLoaded)
  {
    // Re-enable file watcher
    mImpl->fileWatcher = std::make_unique<choc::file::Watcher>(
        mImpl->dspFilePath,
        [this](const choc::file::Watcher::Event& event)
        {
          if (event.eventType == choc::file::Watcher::EventType::modified)
          {
            loadDSP(mImpl->dspFilePath.c_str(), mImpl->libraryPaths);
            if (mImpl->reloadCallback)
            {
              mImpl->reloadCallback();
            }
          }
        });
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
bool FaustPlugin<MaxParameters, InputChannels, OutputChannels>::isHotReloadEnabled() const
{
  return mImpl->hotReloadEnabled;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::setReloadCallback(ReloadCallback callback)
{
  mImpl->reloadCallback = std::move(callback);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
std::size_t FaustPlugin<MaxParameters, InputChannels, OutputChannels>::activeParameterCount() const
{
  return mImpl->activeParameterCount;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
const ParameterMapping& FaustPlugin<MaxParameters, InputChannels, OutputChannels>::getParameterMapping(std::size_t index) const
{
  static const ParameterMapping emptyMapping{};
  if (index < mImpl->activeParameterCount)
  {
    return sParameterMappings[index];
  }
  return emptyMapping;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
const std::string& FaustPlugin<MaxParameters, InputChannels, OutputChannels>::getLastError() const
{
  return mImpl->lastError;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
bool FaustPlugin<MaxParameters, InputChannels, OutputChannels>::isDSPLoaded() const
{
  return mImpl->dspLoaded;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
const std::string& FaustPlugin<MaxParameters, InputChannels, OutputChannels>::getDSPName() const
{
  return mImpl->dspName;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
bool FaustPlugin<MaxParameters, InputChannels, OutputChannels>::isPolyphonic() const
{
  return mImpl->isPolyphonic;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
int FaustPlugin<MaxParameters, InputChannels, OutputChannels>::getVoiceCount() const
{
  return mImpl->voiceCount;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::sendMidiNoteOn(uint8_t channel, uint8_t note, float velocity)
{
  if (!mImpl->isPolyphonic)
    return;

  MidiEvent event = MidiEvent::noteOn(channel, note, velocity);
  mImpl->midiEventQueue.push(event);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::sendMidiNoteOff(uint8_t channel, uint8_t note)
{
  if (!mImpl->isPolyphonic)
    return;

  MidiEvent event = MidiEvent::noteOff(channel, note);
  mImpl->midiEventQueue.push(event);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::sendMidiPitchBend(uint8_t channel, float value)
{
  if (!mImpl->isPolyphonic)
    return;

  MidiEvent event = MidiEvent::pitchBendEvent(channel, value);
  mImpl->midiEventQueue.push(event);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::sendMidiControlChange(uint8_t channel, uint8_t controller, float value)
{
  if (!mImpl->isPolyphonic)
    return;

  MidiEvent event = MidiEvent::controlChange(channel, controller, value);
  mImpl->midiEventQueue.push(event);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
std::string FaustPlugin<MaxParameters, InputChannels, OutputChannels>::generateWebViewHTML() const
{
  return generateFaustWebViewHTML(sParameterMappings.data(), mImpl->activeParameterCount, mImpl->dspName, mImpl->lastError, mImpl->isPolyphonic);
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::updateParameterInfos()
{
  for (std::size_t i = 0; i < mImpl->activeParameterCount; ++i)
  {
    const auto& mapping = sParameterMappings[i];
    sParameterInfos[i] = ParameterInfo{
        .name = mapping.name,
        .shortName = mapping.shortName,
        .minValue = mapping.min,
        .maxValue = mapping.max,
        .defaultValue = mapping.init,
        .flags = mapping.flags,
        .unit = mapping.unit};
  }

  // Mark remaining as hidden with placeholder names (VST3 requires non-empty names)
  // Use static storage for placeholder names since ParameterInfo uses string_view
  static std::array<std::string, MaxParameters> sPlaceholderNames;
  static bool placeholdersInitialized = false;

  if (!placeholdersInitialized)
  {
    for (std::size_t i = 0; i < MaxParameters; ++i)
    {
      sPlaceholderNames[i] = "Reserved " + std::to_string(i);
    }
    placeholdersInitialized = true;
  }

  for (std::size_t i = mImpl->activeParameterCount; i < MaxParameters; ++i)
  {
    sParameterInfos[i] = ParameterInfo{
        .name = sPlaceholderNames[i],
        .shortName = sPlaceholderNames[i],
        .minValue = 0.0,
        .maxValue = 1.0,
        .defaultValue = 0.0,
        .flags = ParameterFlags::Hidden,
        .unit = ParameterUnit::Generic};
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::syncParametersToZones() noexcept
{
  for (std::size_t i = 0; i < mImpl->activeParameterCount; ++i)
  {
    if (mImpl->zones[i])
    {
      *mImpl->zones[i] = static_cast<float>(mImpl->parameterValues[i].load(std::memory_order_relaxed));
    }
  }
}

// Static callback for AUv2 helper view removal notification
// When the host removes the helper view, this is called to clean up the WebView
template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
static void faustEditorDestroyCallback(void* context)
{
  auto* plugin = static_cast<FaustPlugin<MaxParameters, InputChannels, OutputChannels>*>(context);
  if (plugin)
  {
    // Clean up WebView but don't release helper (it's being removed by host)
    plugin->destroyEditorInternal(false);
  }
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::destroyEditorInternal(bool releaseHelper)
{
  if (mImpl->webView)
  {
#if defined(__APPLE__) || defined(_WIN32)
    // Only remove from parent if we added it (not for AUv2 helper view case)
    if (mImpl->editorParentView)
    {
      removeWebViewFromParent(mImpl->webView->getViewHandle());
    }
#endif
    mImpl->webView.reset();
  }

#if defined(__APPLE__) || defined(_WIN32)
  // Release helper view if requested (when we're closing, not when host removes it)
  if (releaseHelper && mImpl->helperView)
  {
    releaseWebViewHelper(mImpl->helperView);
  }
#endif
  mImpl->helperView = nullptr;
  mImpl->editorParentView = nullptr;
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void* FaustPlugin<MaxParameters, InputChannels, OutputChannels>::createEditor(void* parentView, WindowType windowType)
{
  (void)windowType;  // Currently unused - WebView handles platform differences

  // Create WebView
  choc::ui::WebView::Options options;
  options.enableDebugMode = true;  // Enable for development

  // A WebView cannot be used until it reports that it is ready, which happens during its
  // construction on macOS and Linux but later, on the message thread, on Windows. The view
  // is passed in because mImpl->webView is not yet assigned when this runs during construction.
  options.webviewIsReady = [this](choc::ui::WebView& webView)
  {
    // Bind setParameter function for JavaScript to call
    webView.bind("setParameter", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() >= 2)
      {
        auto index = static_cast<std::size_t>(args[0].getInt64());
        auto value = args[1].getFloat64();

        if (index < MaxParameters)
        {
          setParameterValue(index, value);
        }
      }
      return {};
    });

    // Bind MIDI functions for virtual keyboard (only if polyphonic)
    if (mImpl->isPolyphonic)
    {
      webView.bind("sendMidiNoteOn", [this](const choc::value::ValueView& args) -> choc::value::Value
      {
        if (args.isArray() && args.size() >= 3)
        {
          auto channel = static_cast<uint8_t>(args[0].getInt64());
          auto note = static_cast<uint8_t>(args[1].getInt64());
          auto velocity = static_cast<float>(args[2].getFloat64());
          sendMidiNoteOn(channel, note, velocity);
        }
        return {};
      });

      webView.bind("sendMidiNoteOff", [this](const choc::value::ValueView& args) -> choc::value::Value
      {
        if (args.isArray() && args.size() >= 2)
        {
          auto channel = static_cast<uint8_t>(args[0].getInt64());
          auto note = static_cast<uint8_t>(args[1].getInt64());
          sendMidiNoteOff(channel, note);
        }
        return {};
      });
    }

    // Script that shows the current parameter values. It is part of the page rather than
    // evaluated afterwards, so it cannot run before the page has loaded.
    std::ostringstream script;
    script << "<script>\n";
    for (std::size_t i = 0; i < mImpl->activeParameterCount; ++i)
    {
      auto value = getParameterValue(i);
      script << "if (typeof updateParameter === 'function') updateParameter(" << i << ", " << value << ");\n";
    }
    script << "</script>\n";

    // Generate and set HTML content
    auto html = generateWebViewHTML();
    html.insert(std::min(html.rfind("</body>"), html.size()), script.str());
    webView.setHTML(html);
  };

  mImpl->webView = std::make_unique<choc::ui::WebView>(options);
  mImpl->editorParentView = parentView;

  // Get the native view handle
  void* viewHandle = mImpl->webView->getViewHandle();
  auto size = defaultEditorSize();

#if defined(__APPLE__) || defined(_WIN32)
  if (parentView == nullptr)
  {
    // AUv2 case: Create a standalone helper view containing the WebView
    // The helper view will notify us via callback when the host removes it
    mImpl->helperView = createWebViewHelper(
      viewHandle,
      size.width,
      size.height,
      faustEditorDestroyCallback<MaxParameters, InputChannels, OutputChannels>,
      this
    );
    return mImpl->helperView;  // Return helper view to host
  }
  else
  {
    // VST3/CLAP case: Add WebView to the provided parent view
    addWebViewToParent(viewHandle, parentView, size.width, size.height);
    return viewHandle;
  }
#else
  (void)size;
  return viewHandle;
#endif
}

template<std::size_t MaxParameters, std::size_t InputChannels, std::size_t OutputChannels>
void FaustPlugin<MaxParameters, InputChannels, OutputChannels>::destroyEditor()
{
  destroyEditorInternal(true);  // Release helper if we're closing
}

} // namespace mplug::faust
