#pragma once

#include <mplug/mplug.h>
#include <wclap-bridge.h>

#include <clap/clap.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

class MPlugWClapHost
{
public:
  // Static metadata
  static constexpr std::string_view name() { return "WCLAP Host"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"Input", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 1; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    // Dry/wet mix parameter (path is set via state)
    constexpr std::array<mplug::ParameterInfo, 1> sParameters = {{
      {.name = "Mix",
       .shortName = "Mix",
       .minValue = 0.0,
       .maxValue = 100.0,
       .defaultValue = 100.0,
       .flags = mplug::ParameterFlags::Automatable,
       .unit = mplug::ParameterUnit::Percent},
    }};
    return sParameters[index];
  }

  // Editor support
  static constexpr bool hasEditor() { return true; }
  static constexpr mplug::EditorSize defaultEditorSize() { return {500, 300}; }

  void* createEditor(void* parentView, mplug::WindowType windowType);
  void destroyEditor();

  // Get hosted plugin name for UI
  const std::string& getHostedPluginName() const { return mHostedPluginName; }

  // Constructor/destructor
  MPlugWClapHost();
  ~MPlugWClapHost();

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept;

  // Parameters
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  // State (used to store WCLAP path)
  std::vector<uint8_t> saveState() const;
  bool loadState(const uint8_t* data, std::size_t size);

  // Set WCLAP path (called from state load or externally)
  bool setWclapPath(const std::string& path);
  const std::string& getWclapPath() const { return mWclapPath; }

private:
  // Load/unload the hosted WCLAP
  bool loadWclap();
  void unloadWclap();

  // Create minimal CLAP host interface for the hosted plugin
  static const clap_host* getHostInterface();

  // WCLAP hosting
  std::string mWclapPath;
  std::string mHostedPluginName;
  void* mWclapHandle = nullptr;
  const clap_plugin_factory* mFactory = nullptr;
  std::atomic<const clap_plugin*> mHostedPlugin{nullptr};
  std::atomic<bool> mHostedPluginActive{false};

  // Editor
  void* mEditorView = nullptr;

  // Audio processing state
  double mSampleRate = 44100.0;
  int mMaxBlockSize = 512;
  std::atomic<double> mMix{100.0};

  // Thread safety for loading
  mutable std::mutex mLoadMutex;

  // Buffers for CLAP process
  std::vector<float> mTempBufferL;
  std::vector<float> mTempBufferR;
  std::vector<float> mTempOutputL;
  std::vector<float> mTempOutputR;

  // Global init tracking
  static std::atomic<int> sInstanceCount;
  static bool sGlobalInitDone;
};

static_assert(mplug::Plugin<MPlugWClapHost>, "MPlugWClapHost must satisfy the Plugin concept");
