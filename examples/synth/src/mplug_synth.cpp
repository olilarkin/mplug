#include "mplug_synth.h"

void MPlugSynth::prepare(double sampleRate, int /*maxBlockSize*/)
{
  mSampleRate = sampleRate;
}

void MPlugSynth::reset()
{
  mPhase = 0.0;
}

void MPlugSynth::process(choc::buffer::ChannelArrayView<const float> /*inputs*/,
                         choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = outputs.getNumChannels();

  // Read parameters
  const double frequency = mFrequency.load(std::memory_order_relaxed);
  const double amplitude = mAmplitude.load(std::memory_order_relaxed) * 0.01;  // Convert from percent
  const double gate = mGate.load(std::memory_order_relaxed);

  // Calculate phase increment per sample
  const double phaseIncrement = (kTwoPi * frequency) / mSampleRate;

  // Generate sine wave
  for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
  {
    // Generate sample with gate control
    const auto sample = static_cast<float>(std::sin(mPhase) * amplitude * gate);

    // Write to all output channels
    for (choc::buffer::ChannelCount ch = 0; ch < numChannels; ++ch)
    {
      outputs.getSample(ch, frame) = sample;
    }

    // Advance phase
    mPhase += phaseIncrement;
    if (mPhase >= kTwoPi)
    {
      mPhase -= kTwoPi;
    }
  }
}

double MPlugSynth::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0: return mFrequency.load(std::memory_order_relaxed);
    case 1: return mAmplitude.load(std::memory_order_relaxed);
    case 2: return mGate.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void MPlugSynth::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mFrequency.store(value, std::memory_order_relaxed); break;
    case 1: mAmplitude.store(value, std::memory_order_relaxed); break;
    case 2: mGate.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
