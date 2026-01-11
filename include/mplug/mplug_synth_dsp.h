#pragma once

// MPlug Synth DSP Utilities
//
// Building blocks for synthesizer voices:
// - ADSR envelope generator
// - Anti-aliased oscillator (PolyBLEP)
// - State-variable filter (2-pole resonant)

#include <algorithm>
#include <cmath>

namespace mplug::synth
{

/// ADSR envelope generator
/// Generates attack-decay-sustain-release envelope with velocity scaling
class ADSR
{
public:
  struct Parameters
  {
    float attackSeconds = 0.01f;
    float decaySeconds = 0.1f;
    float sustainLevel = 0.7f;
    float releaseSeconds = 0.3f;
  };

  void setParameters(const Parameters& params) { mParams = params; }
  void setSampleRate(double sampleRate) { mSampleRate = sampleRate; }

  /// Trigger the envelope (call on note-on)
  void trigger(float velocity = 1.0f)
  {
    mVelocity = velocity;
    mStage = Stage::Attack;
    // Don't reset level - allows smooth retrigger from current position
  }

  /// Release the envelope (call on note-off)
  void release()
  {
    if (mStage != Stage::Idle)
    {
      mStage = Stage::Release;
      mReleaseStartLevel = mLevel;
    }
  }

  /// Process one sample, returns envelope value (0.0 to 1.0)
  float process() noexcept
  {
    const float sr = static_cast<float>(mSampleRate);

    switch (mStage)
    {
      case Stage::Attack:
      {
        float attackRate = 1.0f / std::max(mParams.attackSeconds * sr, 1.0f);
        mLevel += attackRate;
        if (mLevel >= 1.0f)
        {
          mLevel = 1.0f;
          mStage = Stage::Decay;
        }
        break;
      }

      case Stage::Decay:
      {
        float decayRate = (1.0f - mParams.sustainLevel) / std::max(mParams.decaySeconds * sr, 1.0f);
        mLevel -= decayRate;
        if (mLevel <= mParams.sustainLevel)
        {
          mLevel = mParams.sustainLevel;
          mStage = Stage::Sustain;
        }
        break;
      }

      case Stage::Sustain:
        mLevel = mParams.sustainLevel;
        break;

      case Stage::Release:
      {
        float releaseRate = mReleaseStartLevel / std::max(mParams.releaseSeconds * sr, 1.0f);
        mLevel -= releaseRate;
        if (mLevel <= 0.0f)
        {
          mLevel = 0.0f;
          mStage = Stage::Idle;
        }
        break;
      }

      case Stage::Idle:
        mLevel = 0.0f;
        break;
    }

    return mLevel * mVelocity;
  }

  bool isActive() const { return mStage != Stage::Idle; }
  bool isReleasing() const { return mStage == Stage::Release; }
  float level() const { return mLevel * mVelocity; }

  void reset()
  {
    mStage = Stage::Idle;
    mLevel = 0.0f;
  }

private:
  enum class Stage
  {
    Idle,
    Attack,
    Decay,
    Sustain,
    Release
  };

  Parameters mParams;
  double mSampleRate = 44100.0;
  Stage mStage = Stage::Idle;
  float mLevel = 0.0f;
  float mReleaseStartLevel = 0.0f;
  float mVelocity = 1.0f;
};

/// Anti-aliased oscillator using PolyBLEP
/// Supports sine, sawtooth, square, and triangle waveforms
class Oscillator
{
public:
  enum class Waveform
  {
    Sine,
    Saw,
    Square,
    Triangle
  };

  void setWaveform(Waveform wf) { mWaveform = wf; }
  void setSampleRate(double sampleRate) { mSampleRate = sampleRate; }

  /// Process one sample at the given frequency
  float process(float frequencyHz) noexcept
  {
    float output = 0.0f;
    float phaseIncrement = frequencyHz / static_cast<float>(mSampleRate);

    // Clamp to avoid aliasing at very high frequencies
    phaseIncrement = std::min(phaseIncrement, 0.49f);

    switch (mWaveform)
    {
      case Waveform::Sine:
        output = std::sin(mPhase * kTwoPi);
        break;

      case Waveform::Saw:
        // Naive sawtooth: -1 to +1
        output = 2.0f * mPhase - 1.0f;
        // Apply PolyBLEP at discontinuity
        output -= polyBlep(mPhase, phaseIncrement);
        break;

      case Waveform::Square:
        // Naive square
        output = mPhase < 0.5f ? 1.0f : -1.0f;
        // Apply PolyBLEP at both edges
        output += polyBlep(mPhase, phaseIncrement);
        output -= polyBlep(std::fmod(mPhase + 0.5f, 1.0f), phaseIncrement);
        break;

      case Waveform::Triangle:
        // Triangle from integrated square (no anti-aliasing needed, already bandlimited)
        output = mPhase < 0.5f ? 4.0f * mPhase - 1.0f : 3.0f - 4.0f * mPhase;
        break;
    }

    // Advance phase
    mPhase += phaseIncrement;
    if (mPhase >= 1.0f)
      mPhase -= 1.0f;

    return output;
  }

  void reset() { mPhase = 0.0f; }
  float phase() const { return mPhase; }

private:
  static constexpr float kTwoPi = 6.283185307179586f;

  Waveform mWaveform = Waveform::Saw;
  double mSampleRate = 44100.0;
  float mPhase = 0.0f;

  /// PolyBLEP (Polynomial Band-Limited Step) for anti-aliasing
  /// Softens discontinuities to reduce aliasing
  static float polyBlep(float phase, float phaseInc) noexcept
  {
    // Check if we're near the discontinuity (within one sample)
    if (phase < phaseInc)
    {
      float t = phase / phaseInc;
      return t + t - t * t - 1.0f;
    }
    else if (phase > 1.0f - phaseInc)
    {
      float t = (phase - 1.0f) / phaseInc;
      return t * t + t + t + 1.0f;
    }
    return 0.0f;
  }
};

/// State Variable Filter (SVF)
/// 2-pole resonant filter with lowpass, highpass, and bandpass outputs
/// Based on Andrew Simper's SVF design
class StateVariableFilter
{
public:
  void setSampleRate(double sampleRate)
  {
    mSampleRate = sampleRate;
    recalculate();
  }

  void setParameters(float cutoffHz, float resonance)
  {
    // Clamp cutoff to valid range
    mCutoff = std::clamp(cutoffHz, 20.0f, static_cast<float>(mSampleRate) * 0.49f);
    // Resonance 0-1, where 1 is self-oscillation
    mResonance = std::clamp(resonance, 0.0f, 0.99f);
    recalculate();
  }

  /// Process one sample, returns lowpass output
  float processLowpass(float input) noexcept
  {
    float v0 = input;
    float v3 = v0 - mIc2eq;
    float v1 = mA1 * mIc1eq + mA2 * v3;
    float v2 = mIc2eq + mA2 * mIc1eq + mA3 * v3;
    mIc1eq = 2.0f * v1 - mIc1eq;
    mIc2eq = 2.0f * v2 - mIc2eq;
    return v2; // Lowpass output
  }

  /// Process one sample, returns highpass output
  float processHighpass(float input) noexcept
  {
    float v0 = input;
    float v3 = v0 - mIc2eq;
    float v1 = mA1 * mIc1eq + mA2 * v3;
    float v2 = mIc2eq + mA2 * mIc1eq + mA3 * v3;
    mIc1eq = 2.0f * v1 - mIc1eq;
    mIc2eq = 2.0f * v2 - mIc2eq;
    return v0 - mK * v1 - v2; // Highpass output
  }

  /// Process one sample, returns bandpass output
  float processBandpass(float input) noexcept
  {
    float v0 = input;
    float v3 = v0 - mIc2eq;
    float v1 = mA1 * mIc1eq + mA2 * v3;
    float v2 = mIc2eq + mA2 * mIc1eq + mA3 * v3;
    mIc1eq = 2.0f * v1 - mIc1eq;
    mIc2eq = 2.0f * v2 - mIc2eq;
    return v1; // Bandpass output
  }

  void reset()
  {
    mIc1eq = 0.0f;
    mIc2eq = 0.0f;
  }

  float cutoff() const { return mCutoff; }
  float resonance() const { return mResonance; }

private:
  static constexpr float kPi = 3.14159265358979f;

  double mSampleRate = 44100.0;
  float mCutoff = 1000.0f;
  float mResonance = 0.0f;

  // Filter coefficients
  float mA1 = 0.0f;
  float mA2 = 0.0f;
  float mA3 = 0.0f;
  float mK = 0.0f;

  // State variables
  float mIc1eq = 0.0f;
  float mIc2eq = 0.0f;

  void recalculate()
  {
    float g = std::tan(kPi * mCutoff / static_cast<float>(mSampleRate));
    mK = 2.0f - 2.0f * mResonance; // Q = 1 / (2 - 2*res)
    mA1 = 1.0f / (1.0f + g * (g + mK));
    mA2 = g * mA1;
    mA3 = g * mA2;
  }
};

/// Convert MIDI note number to frequency in Hz
/// A4 (note 69) = 440 Hz
inline constexpr float midiNoteToFrequency(float note)
{
  return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f);
}

/// Convert frequency in Hz to MIDI note number
inline constexpr float frequencyToMidiNote(float frequencyHz)
{
  return 69.0f + 12.0f * std::log2(frequencyHz / 440.0f);
}

} // namespace mplug::synth
