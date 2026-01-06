#include "wclap_host.h"

#include <cstring>

// Static members
std::atomic<int> MPlugWClapHost::sInstanceCount{0};
bool MPlugWClapHost::sGlobalInitDone = false;

// Minimal CLAP host implementation for hosted plugins
namespace
{

void hostLog(const clap_host* /*host*/, clap_log_severity severity, const char* msg)
{
  const char* severityStr = "?";
  switch (severity)
  {
    case CLAP_LOG_DEBUG: severityStr = "DEBUG"; break;
    case CLAP_LOG_INFO: severityStr = "INFO"; break;
    case CLAP_LOG_WARNING: severityStr = "WARN"; break;
    case CLAP_LOG_ERROR: severityStr = "ERROR"; break;
    case CLAP_LOG_FATAL: severityStr = "FATAL"; break;
    case CLAP_LOG_HOST_MISBEHAVING: severityStr = "HOST_MISBEHAVING"; break;
    case CLAP_LOG_PLUGIN_MISBEHAVING: severityStr = "PLUGIN_MISBEHAVING"; break;
  }
  (void)severityStr;
  (void)msg;
  // In a real host, log this somewhere
}

const clap_host_log sHostLog = {.log = hostLog};

const void* hostGetExtension(const clap_host* /*host*/, const char* extensionId)
{
  if (std::strcmp(extensionId, CLAP_EXT_LOG) == 0)
  {
    return &sHostLog;
  }
  return nullptr;
}

void hostRequestRestart(const clap_host* /*host*/) {}
void hostRequestProcess(const clap_host* /*host*/) {}
void hostRequestCallback(const clap_host* /*host*/) {}

const clap_host sHost = {
  .clap_version = CLAP_VERSION,
  .host_data = nullptr,
  .name = "MPlug WCLAP Host",
  .vendor = "MPlug",
  .url = "",
  .version = "1.0.0",
  .get_extension = hostGetExtension,
  .request_restart = hostRequestRestart,
  .request_process = hostRequestProcess,
  .request_callback = hostRequestCallback,
};

}  // namespace

const clap_host* MPlugWClapHost::getHostInterface()
{
  return &sHost;
}

MPlugWClapHost::MPlugWClapHost()
{
  // Initialize wclap-bridge on first instance
  if (sInstanceCount.fetch_add(1) == 0)
  {
    sGlobalInitDone = wclap_global_init(500);  // 500ms timeout
  }
}

MPlugWClapHost::~MPlugWClapHost()
{
  unloadWclap();

  // Deinitialize wclap-bridge on last instance
  if (sInstanceCount.fetch_sub(1) == 1)
  {
    if (sGlobalInitDone)
    {
      wclap_global_deinit();
      sGlobalInitDone = false;
    }
  }
}

void MPlugWClapHost::prepare(double sampleRate, int maxBlockSize)
{
  mSampleRate = sampleRate;
  mMaxBlockSize = maxBlockSize;

  // Allocate temp buffers
  mTempBufferL.resize(static_cast<size_t>(maxBlockSize));
  mTempBufferR.resize(static_cast<size_t>(maxBlockSize));
  mTempOutputL.resize(static_cast<size_t>(maxBlockSize));
  mTempOutputR.resize(static_cast<size_t>(maxBlockSize));

  // Activate hosted plugin if loaded
  std::lock_guard<std::mutex> lock(mLoadMutex);
  const clap_plugin* plugin = mHostedPlugin.load(std::memory_order_acquire);
  if (plugin && !mHostedPluginActive.load(std::memory_order_acquire))
  {
    if (plugin->activate(plugin, sampleRate, 1, static_cast<uint32_t>(maxBlockSize)))
    {
      mHostedPluginActive.store(true, std::memory_order_release);
      plugin->start_processing(plugin);
    }
  }
}

void MPlugWClapHost::reset()
{
  std::lock_guard<std::mutex> lock(mLoadMutex);
  const clap_plugin* plugin = mHostedPlugin.load(std::memory_order_acquire);
  if (plugin && mHostedPluginActive.load(std::memory_order_acquire))
  {
    plugin->reset(plugin);
  }
}

void MPlugWClapHost::process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
{
  const auto numSamples = static_cast<uint32_t>(outputs.getNumFrames());
  const double mix = mMix.load(std::memory_order_relaxed) / 100.0;  // Convert from percent

  // Get channel views
  auto inL = inputs.getChannel(0);
  auto inR = inputs.getChannel(1);
  auto outL = outputs.getChannel(0);
  auto outR = outputs.getChannel(1);

  // Load atomic values into locals (safe for audio thread)
  const clap_plugin* plugin = mHostedPlugin.load(std::memory_order_acquire);
  bool pluginActive = mHostedPluginActive.load(std::memory_order_acquire);

  // Try to process through hosted plugin
  bool processed = false;

  if (plugin && pluginActive)
  {
    // Copy input to temp buffers (choc sample-by-sample)
    for (uint32_t i = 0; i < numSamples; ++i)
    {
      mTempBufferL[i] = inL.getSample(0, i);
      mTempBufferR[i] = inR.getSample(0, i);
    }

    // Build CLAP audio buffers
    float* inputPtrs[2] = {mTempBufferL.data(), mTempBufferR.data()};
    float* outputPtrs[2] = {mTempOutputL.data(), mTempOutputR.data()};

    clap_audio_buffer inputBuffer = {
      .data32 = inputPtrs,
      .data64 = nullptr,
      .channel_count = 2,
      .latency = 0,
      .constant_mask = 0,
    };

    clap_audio_buffer outputBuffer = {
      .data32 = outputPtrs,
      .data64 = nullptr,
      .channel_count = 2,
      .latency = 0,
      .constant_mask = 0,
    };

    // Build CLAP process structure
    clap_process processCtx = {
      .steady_time = -1,
      .frames_count = numSamples,
      .transport = nullptr,
      .audio_inputs = &inputBuffer,
      .audio_outputs = &outputBuffer,
      .audio_inputs_count = 1,
      .audio_outputs_count = 1,
      .in_events = nullptr,
      .out_events = nullptr,
    };

    // Process through hosted plugin
    auto status = plugin->process(plugin, &processCtx);
    processed = (status == CLAP_PROCESS_CONTINUE || status == CLAP_PROCESS_CONTINUE_IF_NOT_QUIET ||
                 status == CLAP_PROCESS_TAIL || status == CLAP_PROCESS_SLEEP);

    if (processed)
    {
      // Copy processed output back to choc buffer
      const float wet = static_cast<float>(mix);
      const float dry = 1.0f - wet;

      for (uint32_t i = 0; i < numSamples; ++i)
      {
        if (mix < 1.0)
        {
          // Apply dry/wet mix
          outL.getSample(0, i) = mTempBufferL[i] * dry + mTempOutputL[i] * wet;
          outR.getSample(0, i) = mTempBufferR[i] * dry + mTempOutputR[i] * wet;
        }
        else
        {
          outL.getSample(0, i) = mTempOutputL[i];
          outR.getSample(0, i) = mTempOutputR[i];
        }
      }
    }
  }

  if (!processed)
  {
    // Pass through if no hosted plugin or processing failed
    for (uint32_t i = 0; i < numSamples; ++i)
    {
      outL.getSample(0, i) = inL.getSample(0, i);
      outR.getSample(0, i) = inR.getSample(0, i);
    }
  }
}

double MPlugWClapHost::getParameterValue(std::size_t index) const
{
  if (index == 0)
  {
    return mMix.load(std::memory_order_relaxed);
  }
  return 0.0;
}

void MPlugWClapHost::setParameterValue(std::size_t index, double value)
{
  if (index == 0)
  {
    mMix.store(value, std::memory_order_relaxed);
  }
}

std::vector<uint8_t> MPlugWClapHost::saveState() const
{
  // Save the WCLAP path as state
  std::vector<uint8_t> state;
  state.reserve(mWclapPath.size() + 1);
  for (char c : mWclapPath)
  {
    state.push_back(static_cast<uint8_t>(c));
  }
  state.push_back(0);  // Null terminator
  return state;
}

bool MPlugWClapHost::loadState(const uint8_t* data, std::size_t size)
{
  if (size == 0)
  {
    return true;
  }

  // Read path from state
  std::string path(reinterpret_cast<const char*>(data), size - 1);
  return setWclapPath(path);
}

bool MPlugWClapHost::setWclapPath(const std::string& path)
{
  std::lock_guard<std::mutex> lock(mLoadMutex);

  if (path == mWclapPath && mHostedPlugin)
  {
    return true;  // Already loaded
  }

  // Unload current plugin
  unloadWclap();

  mWclapPath = path;

  if (!path.empty())
  {
    return loadWclap();
  }
  return true;
}

bool MPlugWClapHost::loadWclap()
{
  if (!sGlobalInitDone)
  {
    return false;
  }

  if (mWclapPath.empty())
  {
    return false;
  }

  // Open the WCLAP
  mWclapHandle = wclap_open(mWclapPath.c_str());
  if (!mWclapHandle)
  {
    return false;
  }

  // Get the plugin factory
  mFactory =
    static_cast<const clap_plugin_factory*>(wclap_get_factory(mWclapHandle, CLAP_PLUGIN_FACTORY_ID));
  if (!mFactory || mFactory->get_plugin_count(mFactory) == 0)
  {
    wclap_close(mWclapHandle);
    mWclapHandle = nullptr;
    mFactory = nullptr;
    return false;
  }

  // Get the first plugin descriptor
  const clap_plugin_descriptor* desc = mFactory->get_plugin_descriptor(mFactory, 0);
  if (!desc)
  {
    wclap_close(mWclapHandle);
    mWclapHandle = nullptr;
    mFactory = nullptr;
    return false;
  }

  // Store plugin name for UI
  mHostedPluginName = desc->name ? desc->name : "Unknown";

  // Create the plugin instance (use local variable until fully initialized)
  const clap_plugin* plugin = mFactory->create_plugin(mFactory, getHostInterface(), desc->id);
  if (!plugin)
  {
    wclap_close(mWclapHandle);
    mWclapHandle = nullptr;
    mFactory = nullptr;
    return false;
  }

  // Initialize the plugin
  if (!plugin->init(plugin))
  {
    plugin->destroy(plugin);
    wclap_close(mWclapHandle);
    mWclapHandle = nullptr;
    mFactory = nullptr;
    return false;
  }

  // Activate if we already have sample rate info
  bool active = false;
  if (mSampleRate > 0 && mMaxBlockSize > 0)
  {
    if (plugin->activate(plugin, mSampleRate, 1, static_cast<uint32_t>(mMaxBlockSize)))
    {
      active = true;
      plugin->start_processing(plugin);
    }
  }

  // Store atomically so audio thread can see complete initialization
  mHostedPlugin.store(plugin, std::memory_order_release);
  mHostedPluginActive.store(active, std::memory_order_release);

  return true;
}

void MPlugWClapHost::unloadWclap()
{
  // First, mark as inactive so audio thread stops using the plugin
  bool wasActive = mHostedPluginActive.exchange(false, std::memory_order_acq_rel);

  // Load and clear the plugin pointer atomically
  const clap_plugin* plugin = mHostedPlugin.exchange(nullptr, std::memory_order_acq_rel);

  if (plugin)
  {
    if (wasActive)
    {
      plugin->stop_processing(plugin);
      plugin->deactivate(plugin);
    }
    plugin->destroy(plugin);
  }

  mFactory = nullptr;
  mHostedPluginName.clear();

  if (mWclapHandle)
  {
    wclap_close(mWclapHandle);
    mWclapHandle = nullptr;
  }
}
