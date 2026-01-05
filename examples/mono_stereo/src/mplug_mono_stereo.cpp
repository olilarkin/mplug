#include "mplug_mono_stereo.h"

#include <cmath>

void MonoToStereo::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
}

void MonoToStereo::reset()
{
  // No state to reset
}

void MonoToStereo::process(choc::buffer::ChannelArrayView<const float> inputs,
                           choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const double pan = mPan.load(std::memory_order_relaxed);

  // Calculate panning gains using constant-power panning law
  // pan: -1 = full left, 0 = center, +1 = full right
  const auto panNormalized = static_cast<float>((pan + 1.0) * 0.5); // 0 to 1
  const auto angle = panNormalized * 3.14159265f * 0.5f;
  const auto leftGain = std::cos(angle);
  const auto rightGain = std::sin(angle);

  const auto numFrames = outputs.getNumFrames();

  // Get input (mono) and outputs (stereo)
  auto inputChannel = inputs.getChannel(0);
  auto leftOutput = outputs.getChannel(0);
  auto rightOutput = outputs.getChannel(1);

  for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
  {
    const auto sample = inputChannel.getSample(0, frame);
    leftOutput.getSample(0, frame) = sample * leftGain;
    rightOutput.getSample(0, frame) = sample * rightGain;
  }
}

double MonoToStereo::getParameterValue(std::size_t index) const
{
  if (index == 0)
  {
    return mPan.load(std::memory_order_relaxed);
  }
  return 0.0;
}

void MonoToStereo::setParameterValue(std::size_t index, double value)
{
  if (index == 0)
  {
    mPan.store(value, std::memory_order_relaxed);
  }
}
