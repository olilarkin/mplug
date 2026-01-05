#include "surround_reverb.h"

#include <algorithm>
#include <cmath>

void SurroundReverb::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;

  // Prime delay times in samples for each comb filter (different per channel for richness)
  // These are chosen to be mutually prime to avoid metallic resonances
  constexpr std::array<std::array<double, kDelaysPerChannel>, kNumChannels> delayTimesMs = {{
    {29.7, 37.1, 41.1, 43.7},   // Left
    {31.1, 38.3, 42.3, 45.3},   // Right
    {27.3, 35.7, 39.7, 47.1},   // Center
    {25.1, 33.3, 37.3, 49.7},   // LFE
    {28.1, 36.1, 40.1, 44.3},   // Left Surround
    {30.3, 39.1, 43.3, 46.7}    // Right Surround
  }};

  for (std::size_t ch = 0; ch < kNumChannels; ++ch)
  {
    for (std::size_t d = 0; d < kDelaysPerChannel; ++d)
    {
      auto& delay = mDelayLines[ch][d];
      delay.delaySamples = static_cast<std::size_t>(delayTimesMs[ch][d] * 0.001 * sampleRate);
      delay.buffer.resize(std::max(delay.delaySamples + 1, std::size_t(1)));
      delay.writePos = 0;
    }
  }

  reset();
}

void SurroundReverb::reset()
{
  for (auto& channelDelays : mDelayLines)
  {
    for (auto& delay : channelDelays)
    {
      std::fill(delay.buffer.begin(), delay.buffer.end(), 0.0f);
      delay.writePos = 0;
    }
  }
}

void SurroundReverb::process(choc::buffer::ChannelArrayView<const float> inputs,
                              choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const auto mix = static_cast<float>(mMix.load(std::memory_order_relaxed) / 100.0);
  const auto decay = static_cast<float>(mDecay.load(std::memory_order_relaxed));

  // Calculate feedback coefficient from decay time
  // Using Schroeder's formula: g = 10^(-3 * delay / (decay * sampleRate))
  // Simplified for average delay time
  const auto avgDelayMs = 40.0; // Average of our delay times
  const auto feedback = static_cast<float>(
    std::pow(10.0, -3.0 * avgDelayMs * 0.001 / decay)
  );

  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = std::min(outputs.getNumChannels(), inputs.getNumChannels());
  const auto actualChannels = std::min(static_cast<std::size_t>(numChannels), kNumChannels);

  for (std::size_t ch = 0; ch < actualChannels; ++ch)
  {
    auto inChannel = inputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
    auto outChannel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));

    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      const auto dry = inChannel.getSample(0, frame);
      float wet = 0.0f;

      // Sum output from all comb filters
      for (std::size_t d = 0; d < kDelaysPerChannel; ++d)
      {
        auto& delay = mDelayLines[ch][d];
        if (delay.buffer.empty()) continue;

        // Read from delay line
        const auto readPos = (delay.writePos + delay.buffer.size() - delay.delaySamples)
                             % delay.buffer.size();
        const auto delayed = delay.buffer[readPos];

        // Write input + feedback to delay line
        delay.buffer[delay.writePos] = dry + delayed * feedback;

        // Advance write position
        delay.writePos = (delay.writePos + 1) % delay.buffer.size();

        wet += delayed;
      }

      // Normalize wet signal and mix
      wet /= static_cast<float>(kDelaysPerChannel);
      outChannel.getSample(0, frame) = dry * (1.0f - mix) + wet * mix;
    }
  }

  // Zero any remaining output channels
  for (auto ch = actualChannels; ch < static_cast<std::size_t>(outputs.getNumChannels()); ++ch)
  {
    auto outChannel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
    for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
    {
      outChannel.getSample(0, frame) = 0.0f;
    }
  }
}

double SurroundReverb::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0: return mMix.load(std::memory_order_relaxed);
    case 1: return mDecay.load(std::memory_order_relaxed);
    case 2: return mPreDelayMs.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void SurroundReverb::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mMix.store(value, std::memory_order_relaxed); break;
    case 1: mDecay.store(value, std::memory_order_relaxed); break;
    case 2: mPreDelayMs.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
