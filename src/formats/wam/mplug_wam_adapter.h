#pragma once

// WAM (Web Audio Modules) adapter for mplug plugins
// Compiles plugin to WebAssembly with Emscripten bindings for AudioWorklet integration

#include <mplug/mplug_plugin.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mplug::wam
{

// WAM render quantum (Web Audio standard)
static constexpr int kRenderQuantumFrames = 128;

template<Plugin PluginType>
class WamAdapter
{
public:
  WamAdapter() = default;
  ~WamAdapter() = default;

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize)
  {
    mSampleRate = sampleRate;
    mMaxBlockSize = maxBlockSize;

    // Pre-allocate channel pointer arrays
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);

    // Allocate scratch buffers for silence/discard
    mSilenceBuffer.resize(static_cast<std::size_t>(maxBlockSize), 0.0f);
    mDiscardBuffer.resize(static_cast<std::size_t>(maxBlockSize), 0.0f);

    mPlugin.prepare(sampleRate, maxBlockSize);
  }

  void reset()
  {
    mPlugin.reset();
  }

  // Audio processing - called from JavaScript AudioWorkletProcessor
  // inputBuffer and outputBuffer are interleaved float arrays from JavaScript
  void process(const float* inputBuffer, float* outputBuffer, int frameCount,
               int inputChannelCount, int outputChannelCount) noexcept
  {
    // Deinterleave input buffer into channel pointers
    const auto pluginInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto pluginOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    const auto actualInputChannels = std::min(static_cast<std::size_t>(inputChannelCount), pluginInputChannels);
    const auto actualOutputChannels = std::min(static_cast<std::size_t>(outputChannelCount), pluginOutputChannels);

    // Set up input channel pointers
    for (std::size_t ch = 0; ch < pluginInputChannels; ++ch)
    {
      if (ch < actualInputChannels && inputBuffer)
      {
        // Input buffer is planar (channel-by-channel) as passed from Web Audio
        mInputChannelPointers[ch] = inputBuffer + ch * frameCount;
      }
      else
      {
        mInputChannelPointers[ch] = mSilenceBuffer.data();
      }
    }

    // Set up output channel pointers
    for (std::size_t ch = 0; ch < pluginOutputChannels; ++ch)
    {
      if (ch < actualOutputChannels && outputBuffer)
      {
        mOutputChannelPointers[ch] = outputBuffer + ch * frameCount;
      }
      else
      {
        mOutputChannelPointers[ch] = mDiscardBuffer.data();
      }
    }

    // Create buffer views and process
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const float* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputChannelPointers.data(),
      static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount));

    mPlugin.process(inputView, outputView);
  }

  // Parameter access
  double getParameterValue(std::size_t index) const
  {
    if (index < PluginType::parameterCount())
    {
      return mPlugin.getParameterValue(index);
    }
    return 0.0;
  }

  void setParameterValue(std::size_t index, double value)
  {
    if (index < PluginType::parameterCount())
    {
      mPlugin.setParameterValue(index, value);
    }
  }

  // Static metadata accessors
  static constexpr std::size_t parameterCount() { return PluginType::parameterCount(); }
  static constexpr std::size_t inputBusCount() { return PluginType::inputBusCount(); }
  static constexpr std::size_t outputBusCount() { return PluginType::outputBusCount(); }

  static constexpr int inputChannelCount()
  {
    return totalInputChannels<PluginType>();
  }

  static constexpr int outputChannelCount()
  {
    return totalOutputChannels<PluginType>();
  }

private:
  PluginType mPlugin;
  double mSampleRate = 44100.0;
  int mMaxBlockSize = kRenderQuantumFrames;
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
  std::vector<float> mSilenceBuffer;
  std::vector<float> mDiscardBuffer;
};

}  // namespace mplug::wam
