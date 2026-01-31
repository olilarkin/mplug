// MPlug Faust Architecture File (Production Mode)
//
// This file is used by the Faust compiler to generate mPlug-compatible C++ code.
// Usage: faust -a mplug_faust_arch.cpp -o output.cpp input.dsp
// Then compile with -DFAUST_CLASS_NAME=YourPluginName
//
// Supports polyphonic instruments via MIDI (freq/gate/gain parameters)

#pragma once

#include <mplug/mplug.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <vector>

// Faust architecture base classes
#include <faust/dsp/dsp.h>
#include <faust/gui/UI.h>
#include <faust/gui/meta.h>

// Faust intrinsics
<<includeIntrinsic>>

// Faust class definition placeholder (generates class mydsp : public dsp)
<<includeclass>>

// Default max parameters if not defined
#ifndef FAUST_MAX_PARAMETERS
#define FAUST_MAX_PARAMETERS 64
#endif

// Default polyphony if not defined
#ifndef FAUST_POLYPHONY
#define FAUST_POLYPHONY 8
#endif

// Parameter info collector
struct FaustParamInfo
{
  const char* name = "";
  double init = 0.0;
  double min = 0.0;
  double max = 1.0;
  double step = 0.01;
  FAUSTFLOAT* zone = nullptr;
  bool isButton = false;
};

template<std::size_t MaxParams>
class ParameterCollector : public UI
{
public:
  void openTabBox(const char*) override {}
  void openHorizontalBox(const char*) override {}
  void openVerticalBox(const char*) override {}
  void closeBox() override {}

  void addButton(const char* label, FAUSTFLOAT* zone) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, 0.0, 0.0, 1.0, 1.0, zone, true};
      ++count;
    }
  }

  void addCheckButton(const char* label, FAUSTFLOAT* zone) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, 0.0, 0.0, 1.0, 1.0, zone, true};
      ++count;
    }
  }

  void addVerticalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addHorizontalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addNumEntry(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    if (count < MaxParams)
    {
      params[count] = {label, init, min, max, step, zone, false};
      ++count;
    }
  }

  void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addSoundfile(const char*, const char*, Soundfile**) override {}

  std::array<FaustParamInfo, MaxParams> params;
  std::size_t count = 0;
};

// Collector for polyphonic control zones (freq, gate, gain)
class PolyZoneCollector : public UI
{
public:
  void openTabBox(const char*) override {}
  void openHorizontalBox(const char*) override {}
  void openVerticalBox(const char*) override {}
  void closeBox() override {}

  void addButton(const char* label, FAUSTFLOAT* zone) override
  {
    checkPolyZone(label, zone);
  }

  void addCheckButton(const char* label, FAUSTFLOAT* zone) override
  {
    checkPolyZone(label, zone);
  }

  void addVerticalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override
  {
    checkPolyZone(label, zone);
  }

  void addHorizontalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override
  {
    checkPolyZone(label, zone);
  }

  void addNumEntry(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT, FAUSTFLOAT) override
  {
    checkPolyZone(label, zone);
  }

  void addHorizontalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addVerticalBargraph(const char*, FAUSTFLOAT*, FAUSTFLOAT, FAUSTFLOAT) override {}
  void addSoundfile(const char*, const char*, Soundfile**) override {}

  FAUSTFLOAT* freqZone = nullptr;
  FAUSTFLOAT* gateZone = nullptr;
  FAUSTFLOAT* gainZone = nullptr;

private:
  void checkPolyZone(const char* label, FAUSTFLOAT* zone)
  {
    // Extract parameter name (after last '/')
    const char* name = label;
    for (const char* p = label; *p; ++p)
    {
      if (*p == '/')
        name = p + 1;
    }

    // Check for standard polyphonic parameter names
    if (strcmp(name, "freq") == 0 || strcmp(name, "frequency") == 0)
      freqZone = zone;
    else if (strcmp(name, "gate") == 0)
      gateZone = zone;
    else if (strcmp(name, "gain") == 0 || strcmp(name, "velocity") == 0)
      gainZone = zone;
  }
};

// Extract short name from Faust label (remove group prefixes)
inline const char* extractShortName(const char* label)
{
  const char* result = label;
  for (const char* p = label; *p; ++p)
  {
    if (*p == '/')
    {
      result = p + 1;
    }
  }
  return result;
}

// Check if parameter is a polyphonic control (should be hidden from host)
inline bool isPolyParam(const char* label)
{
  const char* name = extractShortName(label);
  return (strcmp(name, "freq") == 0 || strcmp(name, "frequency") == 0 ||
          strcmp(name, "gate") == 0 ||
          strcmp(name, "gain") == 0 || strcmp(name, "velocity") == 0);
}

// Helper to get channel counts from DSP
inline int getFaustInputs()
{
  static mydsp dsp;
  return dsp.getNumInputs();
}

inline int getFaustOutputs()
{
  static mydsp dsp;
  return dsp.getNumOutputs();
}

// MIDI note to frequency conversion
inline float midiNoteToFreq(int note)
{
  return 440.0f * std::pow(2.0f, (note - 69) / 12.0f);
}

// Polyphonic voice
struct FaustVoice
{
  mydsp dsp;
  PolyZoneCollector zones;
  int currentNote = -1;  // -1 = free
  bool active = false;

  void init(int sampleRate)
  {
    dsp.init(sampleRate);
    dsp.buildUserInterface(&zones);
  }

  void noteOn(int note, int velocity)
  {
    currentNote = note;
    active = true;
    if (zones.freqZone)
      *zones.freqZone = midiNoteToFreq(note);
    if (zones.gateZone)
      *zones.gateZone = 1.0f;
    if (zones.gainZone)
      *zones.gainZone = velocity / 127.0f;
  }

  void noteOff()
  {
    if (zones.gateZone)
      *zones.gateZone = 0.0f;
    // Don't clear currentNote yet - voice may have release tail
  }

  void clear()
  {
    currentNote = -1;
    active = false;
    dsp.instanceClear();
  }
};

// Helper to initialize static parameter info at program start
struct StaticParamInit
{
  StaticParamInit()
  {
    mydsp dsp;
    ParameterCollector<FAUST_MAX_PARAMETERS> collector;
    dsp.buildUserInterface(&collector);

    std::size_t paramIdx = 0;
    for (std::size_t i = 0; i < collector.count && paramIdx < FAUST_MAX_PARAMETERS; ++i)
    {
      const auto& p = collector.params[i];
      if (!isPolyParam(p.name))
      {
        infos[paramIdx] = mplug::ParameterInfo{
            .name = extractShortName(p.name),
            .shortName = extractShortName(p.name),
            .minValue = p.min,
            .maxValue = p.max,
            .defaultValue = p.init,
            .flags = p.isButton ? (mplug::ParameterFlags::Automatable | mplug::ParameterFlags::Stepped) : mplug::ParameterFlags::Automatable,
            .unit = mplug::ParameterUnit::Generic};
        faustParamMapping[paramIdx] = i;
        ++paramIdx;
      }
    }
    count = paramIdx;

    // Mark remaining as hidden
    for (std::size_t i = paramIdx; i < FAUST_MAX_PARAMETERS; ++i)
    {
      infos[i] = mplug::ParameterInfo{
          .name = "",
          .shortName = "",
          .minValue = 0.0,
          .maxValue = 1.0,
          .defaultValue = 0.0,
          .flags = mplug::ParameterFlags::Hidden,
          .unit = mplug::ParameterUnit::Generic};
    }
  }

  std::array<mplug::ParameterInfo, FAUST_MAX_PARAMETERS> infos;
  std::array<std::size_t, FAUST_MAX_PARAMETERS> faustParamMapping{};
  std::size_t count = 0;
};

// Static instance initialized at program start
static StaticParamInit sStaticParams;

// MPlug plugin class wrapping polyphonic Faust DSP
class FAUST_CLASS_NAME
{
public:
  static constexpr std::size_t kMaxParameters = FAUST_MAX_PARAMETERS;
  static constexpr std::size_t kNumVoices = FAUST_POLYPHONY;

  FAUST_CLASS_NAME()
  {
    // Build UI from first voice to get parameter info
    mVoices[0].dsp.buildUserInterface(&mParamCollector);

    // Copy static param mapping
    mParamCount = sStaticParams.count;
    for (std::size_t i = 0; i < mParamCount; ++i)
    {
      mParamMapping[i] = sStaticParams.faustParamMapping[i];
      mParameterValues[i].store(sStaticParams.infos[i].defaultValue, std::memory_order_relaxed);
    }
  }

  // Static metadata
  static constexpr std::string_view name()
  {
#define MPLUG_STRINGIFY_HELPER(x) #x
#define MPLUG_STRINGIFY(x) MPLUG_STRINGIFY_HELPER(x)
    return MPLUG_STRINGIFY(FAUST_CLASS_NAME);
#undef MPLUG_STRINGIFY
#undef MPLUG_STRINGIFY_HELPER
  }

  static constexpr bool processesMidi() { return true; }

  static std::size_t inputBusCount() { return getFaustInputs() > 0 ? 1 : 0; }
  static constexpr std::size_t outputBusCount() { return 1; }

  static mplug::BusInfo inputBusInfo(std::size_t)
  {
    return {"Input", getFaustInputs()};
  }

  static mplug::BusInfo outputBusInfo(std::size_t)
  {
    return {"Output", getFaustOutputs()};
  }

  static constexpr std::size_t parameterCount() { return kMaxParameters; }

  static mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    // Use statically-initialized parameter info
    if (index < sStaticParams.count)
    {
      return sStaticParams.infos[index];
    }
    return mplug::ParameterInfo{
        .name = "",
        .shortName = "",
        .minValue = 0.0,
        .maxValue = 1.0,
        .defaultValue = 0.0,
        .flags = mplug::ParameterFlags::Hidden,
        .unit = mplug::ParameterUnit::Generic};
  }

  static constexpr bool hasEditor() { return false; }

  void prepare(double sampleRate, int /*maxBlockSize*/)
  {
    mSampleRate = static_cast<int>(sampleRate);

    // Initialize all voices
    for (auto& voice : mVoices)
    {
      voice.init(mSampleRate);
    }

    // Resize mix buffer
    mMixBuffer.resize(getFaustOutputs());
  }

  void reset()
  {
    for (auto& voice : mVoices)
    {
      voice.clear();
    }
  }

  void handleMidiEvent(const mplug::MidiEvent& event) noexcept
  {
    if (event.type == mplug::MidiEvent::Type::NoteOn)
    {
      if (event.note.velocity > 0.0f)
      {
        // Find free voice or steal oldest
        int voiceIdx = findFreeVoice();
        if (voiceIdx >= 0)
        {
          // Convert normalized velocity (0-1) to MIDI velocity (0-127)
          int velocity = static_cast<int>(event.note.velocity * 127.0f);
          mVoices[voiceIdx].noteOn(event.note.note, velocity);
        }
      }
      else
      {
        // Note on with velocity 0 = note off
        for (auto& voice : mVoices)
        {
          if (voice.currentNote == event.note.note)
          {
            voice.noteOff();
            break;
          }
        }
      }
    }
    else if (event.type == mplug::MidiEvent::Type::NoteOff)
    {
      // Find voice playing this note
      for (auto& voice : mVoices)
      {
        if (voice.currentNote == event.note.note)
        {
          voice.noteOff();
          break;
        }
      }
    }
  }

  // Main process function with MIDI events (used by WCLAP and other MIDI-aware hosts)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept
  {
    // Process MIDI events
    for (const auto& event : midiEvents)
    {
      handleMidiEvent(event);
    }

    // Process audio
    processAudio(inputs, outputs);
  }

  // Compatibility overload without MIDI (calls the main function with empty MIDI)
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    process(inputs, outputs, mplug::MidiEventsView{});
  }

private:
  void processAudio(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    const auto numFrames = static_cast<int>(outputs.getNumFrames());
    const auto numOutputChannels = outputs.getNumChannels();

    // Sync non-poly parameters to all voices
    syncParameters();

    // Clear output
    for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
    {
      auto channel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
      std::fill(channel.data.data, channel.data.data + numFrames, 0.0f);
    }

    // Process each voice and mix
    for (auto& voice : mVoices)
    {
      // Set up buffer pointers for this voice
      mInputPtrs.resize(inputs.getNumChannels());
      mOutputPtrs.resize(numOutputChannels);

      for (std::size_t ch = 0; ch < inputs.getNumChannels(); ++ch)
      {
        mInputPtrs[ch] = const_cast<float*>(inputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data);
      }

      // Use temporary buffer for voice output
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
      {
        mMixBuffer[ch].resize(numFrames);
        mOutputPtrs[ch] = mMixBuffer[ch].data();
      }

      // Compute voice
      voice.dsp.compute(numFrames, mInputPtrs.data(), mOutputPtrs.data());

      // Mix into output
      for (std::size_t ch = 0; ch < numOutputChannels; ++ch)
      {
        auto channel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
        for (int i = 0; i < numFrames; ++i)
        {
          channel.data.data[i] += mMixBuffer[ch][i];
        }
      }
    }
  }

public:

  double getParameterValue(std::size_t index) const
  {
    if (index < kMaxParameters)
    {
      return mParameterValues[index].load(std::memory_order_relaxed);
    }
    return 0.0;
  }

  void setParameterValue(std::size_t index, double value)
  {
    if (index < kMaxParameters)
    {
      mParameterValues[index].store(value, std::memory_order_relaxed);
    }
  }

private:
  int findFreeVoice()
  {
    // First, look for a completely free voice
    for (std::size_t i = 0; i < kNumVoices; ++i)
    {
      if (mVoices[i].currentNote < 0)
        return static_cast<int>(i);
    }
    // Voice stealing: return first voice (simple round-robin would be better)
    return 0;
  }

  void syncParameters()
  {
    // Sync non-poly parameters to all voices
    for (std::size_t i = 0; i < mParamCount; ++i)
    {
      const auto srcIdx = mParamMapping[i];
      const auto value = static_cast<FAUSTFLOAT>(mParameterValues[i].load(std::memory_order_relaxed));

      for (auto& voice : mVoices)
      {
        // Re-collect zones for this voice
        ParameterCollector<kMaxParameters> collector;
        voice.dsp.buildUserInterface(&collector);

        if (srcIdx < collector.count && collector.params[srcIdx].zone)
        {
          *collector.params[srcIdx].zone = value;
        }
      }
    }
  }

  std::array<FaustVoice, kNumVoices> mVoices;
  ParameterCollector<kMaxParameters> mParamCollector;
  std::array<std::size_t, kMaxParameters> mParamMapping{};  // Maps plugin param index to Faust param index
  std::size_t mParamCount = 0;
  std::array<std::atomic<double>, kMaxParameters> mParameterValues;
  std::vector<float*> mInputPtrs;
  std::vector<float*> mOutputPtrs;
  std::vector<std::vector<float>> mMixBuffer;
  int mSampleRate = 44100;
};

// Verify concept satisfaction
static_assert(mplug::Plugin<FAUST_CLASS_NAME>, "Generated Faust plugin must satisfy the Plugin concept");
