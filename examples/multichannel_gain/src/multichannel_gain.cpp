#include "multichannel_gain.h"

#include <cmath>

void MultiChannelGain::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
}

void MultiChannelGain::reset()
{
}

void MultiChannelGain::process(choc::buffer::ChannelArrayView<const float> inputs,
                               choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const double gainDb = mGainDb.load(std::memory_order_relaxed);
  const auto gain = static_cast<float>(std::pow(10.0, gainDb / 20.0));

  // Process whatever channels are provided - this plugin works with any channel count
  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      outputChannel.getSample(0, frame) = inputChannel.getSample(0, frame) * gain;
    }
  }
}

double MultiChannelGain::getParameterValue(std::size_t index) const
{
  if (index == 0)
  {
    return mGainDb.load(std::memory_order_relaxed);
  }
  return 0.0;
}

void MultiChannelGain::setParameterValue(std::size_t index, double value)
{
  if (index == 0)
  {
    mGainDb.store(value, std::memory_order_relaxed);
  }
}
