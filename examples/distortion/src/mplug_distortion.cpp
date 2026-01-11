#include "mplug_distortion.h"

#include <algorithm>
#include <cmath>

void MPlugDistortion::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
}

void MPlugDistortion::reset()
{
  // No state to reset for this distortion plugin
}

void MPlugDistortion::process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
{
  // Load parameters atomically
  const float driveDb = static_cast<float>(mDrive.load(std::memory_order_relaxed));
  const auto algorithm = static_cast<distortion::Algorithm>(mAlgorithm.load(std::memory_order_relaxed));
  const float mixPercent = static_cast<float>(mMix.load(std::memory_order_relaxed));
  const float outputDb = static_cast<float>(mOutput.load(std::memory_order_relaxed));

  // Convert dB to linear
  const float driveGain = std::pow(10.0f, driveDb / 20.0f);
  const float outputGain = std::pow(10.0f, outputDb / 20.0f);
  const float wetAmount = mixPercent / 100.0f;
  const float dryAmount = 1.0f - wetAmount;

  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  for (auto ch = 0u; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    for (auto frame = 0u; frame < numFrames; ++frame)
    {
      const float dry = inputChannel.getSample(0, frame);
      float wet = 0.0f;

      // Apply selected distortion algorithm
      switch (algorithm)
      {
        case distortion::Algorithm::HardClip:
          wet = hardClip(dry, driveGain);
          break;
        case distortion::Algorithm::SoftClip:
          wet = softClip(dry, driveGain);
          break;
        case distortion::Algorithm::Tube:
          wet = tubeDistortion(dry, driveGain);
          break;
        case distortion::Algorithm::Foldback:
          wet = foldback(dry, driveGain);
          break;
        case distortion::Algorithm::Bitcrusher:
          wet = bitcrush(dry, driveGain);
          break;
      }

      // Mix dry/wet and apply output gain
      outputChannel.getSample(0, frame) = (dry * dryAmount + wet * wetAmount) * outputGain;
    }
  }
}

double MPlugDistortion::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case ParamIndex::Drive:
      return mDrive.load(std::memory_order_relaxed);
    case ParamIndex::Algorithm:
      return static_cast<double>(mAlgorithm.load(std::memory_order_relaxed));
    case ParamIndex::Mix:
      return mMix.load(std::memory_order_relaxed);
    case ParamIndex::Output:
      return mOutput.load(std::memory_order_relaxed);
    default:
      return 0.0;
  }
}

void MPlugDistortion::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case ParamIndex::Drive:
      mDrive.store(value, std::memory_order_relaxed);
      break;
    case ParamIndex::Algorithm:
      mAlgorithm.store(static_cast<int>(std::round(value)), std::memory_order_relaxed);
      break;
    case ParamIndex::Mix:
      mMix.store(value, std::memory_order_relaxed);
      break;
    case ParamIndex::Output:
      mOutput.store(value, std::memory_order_relaxed);
      break;
  }
}
