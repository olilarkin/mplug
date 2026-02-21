#include "mplug_stress.h"

#include <algorithm>
#include <cmath>
#include <numbers>

void MPlugStress::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;

  // Allocate biquad states for max stages
  for (auto& ch : mBiquadStates)
    ch.resize(stress::kMaxStages);

  // Compute biquad coefficients for 1 kHz lowpass (Direct Form II Transposed)
  const double fc = 1000.0 / sampleRate;
  const double q = 0.707;
  const double w0 = 2.0 * std::numbers::pi * fc;
  const double alpha = std::sin(w0) / (2.0 * q);
  const double cosw0 = std::cos(w0);

  const double a0 = 1.0 + alpha;
  mBiquadCoeffs.b0 = static_cast<float>((1.0 - cosw0) / 2.0 / a0);
  mBiquadCoeffs.b1 = static_cast<float>((1.0 - cosw0) / a0);
  mBiquadCoeffs.b2 = mBiquadCoeffs.b0;
  mBiquadCoeffs.a1 = static_cast<float>((-2.0 * cosw0) / a0);
  mBiquadCoeffs.a2 = static_cast<float>((1.0 - alpha) / a0);

  // FIR: compute power-of-2 delay line size and windowed-sinc coefficients
  const int maxTaps = stress::kMaxStages * kFirTapsPerStage;
  mFirDelayLineSize = 1;
  while (mFirDelayLineSize < maxTaps)
    mFirDelayLineSize <<= 1;
  mFirDelayLineMask = mFirDelayLineSize - 1;

  for (auto& ch : mFirDelayLine)
    ch.resize(mFirDelayLineSize, 0.0f);

  // Generate windowed-sinc lowpass coefficients (cutoff at Nyquist/4)
  mFirCoeffs.resize(maxTaps);
  const double cutoff = 0.25;
  const int center = maxTaps / 2;
  double sum = 0.0;
  for (int i = 0; i < maxTaps; ++i)
  {
    const double n = i - center;
    double sinc = (n == 0) ? 1.0 : std::sin(std::numbers::pi * cutoff * n) / (std::numbers::pi * n);
    // Hann window
    double window = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * i / (maxTaps - 1)));
    mFirCoeffs[i] = static_cast<float>(sinc * window);
    sum += mFirCoeffs[i];
  }
  // Normalize
  for (auto& c : mFirCoeffs)
    c = static_cast<float>(c / sum);

  // Oscillator phases
  for (auto& ch : mOscPhases)
    ch.resize(stress::kMaxStages, 0.0f);

  reset();
}

void MPlugStress::reset()
{
  for (auto& ch : mBiquadStates)
    for (auto& s : ch)
      s = {0, 0};

  for (auto& ch : mFirDelayLine)
    std::fill(ch.begin(), ch.end(), 0.0f);
  mFirWritePos = {0, 0};

  for (auto& ch : mOscPhases)
    std::fill(ch.begin(), ch.end(), 0.0f);
}

void MPlugStress::process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
{
  const auto algo = static_cast<int>(mAlgorithm.load(std::memory_order_relaxed));
  const auto stages = std::clamp(static_cast<int>(mStages.load(std::memory_order_relaxed)), 1, stress::kMaxStages);
  const float mix = static_cast<float>(mMix.load(std::memory_order_relaxed)) / 100.0f;

  const auto numChannels = std::min(inputs.getNumChannels(), outputs.getNumChannels());
  const auto numFrames = inputs.getNumFrames();

  for (auto ch = 0u; ch < numChannels; ++ch)
  {
    auto inputChannel = inputs.getChannel(ch);
    auto outputChannel = outputs.getChannel(ch);

    for (auto frame = 0u; frame < numFrames; ++frame)
    {
      const float dry = inputChannel.getSample(0, frame);
      float wet = dry;

      switch (algo)
      {
        case 0:  // Biquad Cascade
        {
          const auto& c = mBiquadCoeffs;
          float in = wet;
          for (int s = 0; s < stages; ++s)
          {
            auto& st = mBiquadStates[ch][s];
            float out = c.b0 * in + st.z1;
            st.z1 = c.b1 * in - c.a1 * out + st.z2;
            st.z2 = c.b2 * in - c.a2 * out;
            in = out;
          }
          wet = in;
          break;
        }

        case 1:  // FIR Filter
        {
          const int taps = stages * kFirTapsPerStage;
          auto& dl = mFirDelayLine[ch];
          auto& wp = mFirWritePos[ch];

          dl[wp] = wet;

          float acc = 0.0f;
          for (int t = 0; t < taps; ++t)
            acc += dl[(wp - t) & mFirDelayLineMask] * mFirCoeffs[t];

          wp = (wp + 1) & mFirDelayLineMask;
          wet = acc;
          break;
        }

        case 2:  // Waveshaper
        {
          float val = wet;
          for (int s = 0; s < stages; ++s)
            val = std::tanh(val);
          wet = val;
          break;
        }

        case 3:  // Oscillator Bank
        {
          constexpr float twoPi = 2.0f * std::numbers::pi_v<float>;
          const float baseFreq = 110.0f;
          const float phaseInc = twoPi * baseFreq / static_cast<float>(mSampleRate);

          float sum = 0.0f;
          for (int s = 0; s < stages; ++s)
          {
            sum += std::sin(mOscPhases[ch][s]);
            mOscPhases[ch][s] += phaseInc * static_cast<float>(s + 1);
            if (mOscPhases[ch][s] >= twoPi)
              mOscPhases[ch][s] -= twoPi;
          }
          wet = sum / static_cast<float>(stages);
          break;
        }

        default:
          break;
      }

      outputChannel.getSample(0, frame) = dry + mix * (wet - dry);
    }
  }
}

double MPlugStress::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case ParamIndex::Algorithm: return mAlgorithm.load(std::memory_order_relaxed);
    case ParamIndex::Stages: return mStages.load(std::memory_order_relaxed);
    case ParamIndex::Mix: return mMix.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void MPlugStress::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case ParamIndex::Algorithm: mAlgorithm.store(value, std::memory_order_relaxed); break;
    case ParamIndex::Stages: mStages.store(value, std::memory_order_relaxed); break;
    case ParamIndex::Mix: mMix.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
