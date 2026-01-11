#pragma once

// MPlug Faust Integration
//
// Provides support for Faust DSP programs in mPlug plugins.
// Two modes are supported:
// 1. Development mode: Interpreter backend with hot-reload
// 2. Production mode: Pre-compiled C++ from Faust compiler
//
// Usage:
//   #include <mplug/mplug_faust.h>
//
//   class MyFaustPlugin : public mplug::faust::FaustPlugin<64>
//   {
//   public:
//     MyFaustPlugin()
//     {
//       loadDSP("/path/to/my.dsp");
//     }
//
//     static constexpr std::string_view name() { return "My Faust Plugin"; }
//   };

#include "mplug_types.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Forward declarations from Faust
struct UI;
struct Meta;
class dsp;
class interpreter_dsp_factory;

namespace choc::file
{
struct Watcher;
}

namespace mplug::faust
{

// Maximum length for parameter names stored inline
constexpr std::size_t kMaxParameterNameLength = 64;

// Parameter mapping from Faust to mPlug
struct ParameterMapping
{
  char name[kMaxParameterNameLength] = {};
  char shortName[kMaxParameterNameLength] = {};
  char group[kMaxParameterNameLength] = {};
  float* zone = nullptr;  // Pointer to Faust's parameter storage
  double init = 0.0;
  double min = 0.0;
  double max = 1.0;
  double step = 0.01;
  ParameterUnit unit = ParameterUnit::Generic;
  ParameterFlags flags = ParameterFlags::Automatable;
  bool isButton = false;
  bool isReadOnly = false;  // Bargraphs are read-only
};

// Result of compiling Faust DSP code
struct CompileResult
{
  bool success = false;
  std::string errorMessage;
  int inputCount = 0;
  int outputCount = 0;
  std::string name;
};

// Callback for DSP reload events
using ReloadCallback = std::function<void()>;

// Forward declaration of implementation classes
class FaustInterpreter;
class MPlugFaustUI;

// Main Faust plugin template
// MaxParameters: Maximum number of parameters exposed to host (unused params are hidden)
// InputChannels/OutputChannels: Default channel counts
template<std::size_t MaxParameters = 64, std::size_t InputChannels = 2, std::size_t OutputChannels = 2>
class FaustPlugin
{
public:
  FaustPlugin();
  ~FaustPlugin();

  // Move-only (no copy)
  FaustPlugin(FaustPlugin&&) noexcept;
  FaustPlugin& operator=(FaustPlugin&&) noexcept;
  FaustPlugin(const FaustPlugin&) = delete;
  FaustPlugin& operator=(const FaustPlugin&) = delete;

  // Static metadata required by mplug::Plugin concept
  // Note: name() must be provided by derived class
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr BusInfo inputBusInfo(std::size_t) { return {"Input", static_cast<int>(InputChannels)}; }
  static constexpr BusInfo outputBusInfo(std::size_t) { return {"Output", static_cast<int>(OutputChannels)}; }
  static constexpr std::size_t parameterCount() { return MaxParameters; }

  // Parameter info - returns metadata for active params, Hidden flag for unused slots
  static ParameterInfo parameterInfo(std::size_t index);

  // Editor support - WebView UI generated from Faust parameter metadata
  static constexpr bool hasEditor() { return true; }
  static constexpr EditorSize defaultEditorSize() { return {450, 1000}; }

  // Editor creation/destruction (called by plugin formats)
  void* createEditor(void* parentView, WindowType windowType);
  void destroyEditor();

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing (noexcept for RT safety)
  void process(AudioInputsView inputs, AudioOutputsView outputs) noexcept;

  // Processing with MIDI events (for polyphonic instruments)
  void process(AudioInputsView inputs, AudioOutputsView outputs, MidiEventsView midiEvents) noexcept;

  // MIDI capability detection (for plugin concept)
  static constexpr bool processesMidi() { return true; }

  // Parameter access
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  // Faust-specific methods

  // Load DSP from file (enables hot-reload)
  bool loadDSP(const char* dspFilePath, const std::vector<std::string>& libraryPaths = {});

  // Load DSP from string (no hot-reload)
  bool loadDSPFromString(const char* name, const char* dspCode, const std::vector<std::string>& libraryPaths = {});

  // Enable/disable hot-reload (requires loadDSP, not loadDSPFromString)
  void setHotReloadEnabled(bool enabled);
  bool isHotReloadEnabled() const;

  // Set callback for when DSP is reloaded
  void setReloadCallback(ReloadCallback callback);

  // Get active parameter count (may be less than MaxParameters)
  std::size_t activeParameterCount() const;

  // Get parameter mapping info
  const ParameterMapping& getParameterMapping(std::size_t index) const;

  // Get last compile error (if loadDSP returned false)
  const std::string& getLastError() const;

  // Check if DSP is loaded
  bool isDSPLoaded() const;

  // Get DSP name from Faust metadata
  const std::string& getDSPName() const;

  // Polyphony support
  bool isPolyphonic() const;
  int getVoiceCount() const;

  // MIDI control for polyphonic mode (called from UI thread, queued for audio thread)
  void sendMidiNoteOn(uint8_t channel, uint8_t note, float velocity);
  void sendMidiNoteOff(uint8_t channel, uint8_t note);
  void sendMidiPitchBend(uint8_t channel, float value);
  void sendMidiControlChange(uint8_t channel, uint8_t controller, float value);

  // Generate HTML for WebView UI
  std::string generateWebViewHTML() const;

protected:
  // Called after successful DSP load/reload - override to customize behavior
  virtual void onDSPLoaded() {}

private:
  struct Impl;
  std::unique_ptr<Impl> mImpl;

  // Static storage for parameter infos (shared across instances)
  // Must be set before any instance is used
  static inline std::array<ParameterInfo, MaxParameters> sParameterInfos;
  static inline std::array<ParameterMapping, MaxParameters> sParameterMappings;
  static inline std::size_t sActiveParameterCount = 0;

  void updateParameterInfos();
  void syncParametersToZones() noexcept;

  // Internal editor cleanup - called by destroyEditor() and by AUv2 callback
  void destroyEditorInternal(bool releaseHelper);

  // Friend declaration for the AUv2 helper view callback
  template<std::size_t MP, std::size_t IC, std::size_t OC>
  friend void faustEditorDestroyCallback(void* context);
};

// Utility to generate WebView HTML from parameter mappings
std::string generateFaustWebViewHTML(const ParameterMapping* mappings, std::size_t count, std::string_view pluginName,
                                      std::string_view errorMessage = {}, bool isPolyphonic = false);

} // namespace mplug::faust
