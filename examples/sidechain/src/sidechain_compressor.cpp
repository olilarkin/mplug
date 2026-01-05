#include "sidechain_compressor.h"

#include <cmath>
#include <algorithm>

void SidechainCompressor::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
  mEnvelope = 0.0;
}

void SidechainCompressor::reset()
{
  mEnvelope = 0.0;
}

void SidechainCompressor::process(choc::buffer::ChannelArrayView<const float> inputs,
                                   choc::buffer::ChannelArrayView<float> outputs) noexcept
{
  const double thresholdDb = mThreshold.load(std::memory_order_relaxed);
  const double ratio = mRatio.load(std::memory_order_relaxed);
  const double attackMs = mAttackMs.load(std::memory_order_relaxed);
  const double releaseMs = mReleaseMs.load(std::memory_order_relaxed);

  // Convert to linear threshold
  const auto threshold = static_cast<float>(std::pow(10.0, thresholdDb / 20.0));

  // Calculate envelope coefficients
  const auto attackCoef = static_cast<float>(std::exp(-1.0 / (attackMs * 0.001 * mSampleRate)));
  const auto releaseCoef = static_cast<float>(std::exp(-1.0 / (releaseMs * 0.001 * mSampleRate)));

  const auto numFrames = outputs.getNumFrames();
  const auto numInputChannels = inputs.getNumChannels();

  // Main input is channels 0-1, sidechain is channels 2-3
  const bool hasSidechain = numInputChannels >= 4;

  auto mainLeft = inputs.getChannel(0);
  auto mainRight = numInputChannels >= 2 ? inputs.getChannel(1) : inputs.getChannel(0);
  auto scLeft = hasSidechain ? inputs.getChannel(2) : mainLeft;
  auto scRight = hasSidechain ? inputs.getChannel(3) : mainRight;

  auto outLeft = outputs.getChannel(0);
  auto outRight = outputs.getChannel(1);

  auto envelope = static_cast<float>(mEnvelope);

  for (choc::buffer::FrameCount frame = 0; frame < numFrames; ++frame)
  {
    // Get sidechain level (use max of both channels)
    const auto scL = std::abs(scLeft.getSample(0, frame));
    const auto scR = std::abs(scRight.getSample(0, frame));
    const auto scLevel = std::max(scL, scR);

    // Envelope follower (peak detector)
    if (scLevel > envelope)
    {
      envelope = attackCoef * envelope + (1.0f - attackCoef) * scLevel;
    }
    else
    {
      envelope = releaseCoef * envelope + (1.0f - releaseCoef) * scLevel;
    }

    // Calculate gain reduction
    float gain = 1.0f;
    if (envelope > threshold)
    {
      // Amount above threshold in linear scale
      const auto excessDb = 20.0f * std::log10(envelope / threshold);
      // Reduce by (1 - 1/ratio) of the excess
      const auto reductionDb = excessDb * (1.0f - 1.0f / static_cast<float>(ratio));
      gain = std::pow(10.0f, -reductionDb / 20.0f);
    }

    // Apply gain to main signal
    const auto inL = mainLeft.getSample(0, frame);
    const auto inR = mainRight.getSample(0, frame);
    outLeft.getSample(0, frame) = inL * gain;
    outRight.getSample(0, frame) = inR * gain;
  }

  mEnvelope = static_cast<double>(envelope);
}

double SidechainCompressor::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0: return mThreshold.load(std::memory_order_relaxed);
    case 1: return mRatio.load(std::memory_order_relaxed);
    case 2: return mAttackMs.load(std::memory_order_relaxed);
    case 3: return mReleaseMs.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void SidechainCompressor::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mThreshold.store(value, std::memory_order_relaxed); break;
    case 1: mRatio.store(value, std::memory_order_relaxed); break;
    case 2: mAttackMs.store(value, std::memory_order_relaxed); break;
    case 3: mReleaseMs.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
