#pragma once

#include <cmath>

namespace mplug::dsp
{

// =============================================================================
// Decibel Conversion
// =============================================================================

/// Convert decibels to linear amplitude
/// @param dB Decibel value
/// @return Linear amplitude (0.0 to 1.0 for dB <= 0, > 1.0 for dB > 0)
constexpr double dbToLinear(double dB)
{
  return std::pow(10.0, dB / 20.0);
}

/// Convert decibels to linear amplitude (float version)
/// @param dB Decibel value
/// @return Linear amplitude
constexpr float dbToLinearF(float dB)
{
  return std::pow(10.0f, dB / 20.0f);
}

/// Convert linear amplitude to decibels
/// @param linear Linear amplitude (must be > 0)
/// @return Decibel value
constexpr double linearToDb(double linear)
{
  return 20.0 * std::log10(linear);
}

/// Convert linear amplitude to decibels (float version)
/// @param linear Linear amplitude (must be > 0)
/// @return Decibel value
constexpr float linearToDbF(float linear)
{
  return 20.0f * std::log10(linear);
}

// =============================================================================
// Panning
// =============================================================================

/// Calculate constant-power panning gains
/// Uses cos/sin panning law for equal power at center position
/// @param pan Pan position (-1.0 = full left, 0.0 = center, 1.0 = full right)
/// @param leftGain Output: left channel gain
/// @param rightGain Output: right channel gain
inline void constantPowerPan(double pan, double& leftGain, double& rightGain)
{
  // Normalize pan from [-1, 1] to [0, 1]
  const double panNormalized = (pan + 1.0) * 0.5;

  // Convert to angle [0, pi/2]
  constexpr double kPiOver2 = 1.5707963267948966;
  const double angle = panNormalized * kPiOver2;

  leftGain = std::cos(angle);
  rightGain = std::sin(angle);
}

/// Calculate constant-power panning gains (float version)
inline void constantPowerPanF(float pan, float& leftGain, float& rightGain)
{
  const float panNormalized = (pan + 1.0f) * 0.5f;
  constexpr float kPiOver2 = 1.5707963267948966f;
  const float angle = panNormalized * kPiOver2;

  leftGain = std::cos(angle);
  rightGain = std::sin(angle);
}

/// Calculate linear panning gains
/// Uses linear crossfade (not constant power)
/// @param pan Pan position (-1.0 = full left, 0.0 = center, 1.0 = full right)
/// @param leftGain Output: left channel gain
/// @param rightGain Output: right channel gain
constexpr void linearPan(double pan, double& leftGain, double& rightGain)
{
  // Normalize pan from [-1, 1] to [0, 1]
  const double panNormalized = (pan + 1.0) * 0.5;

  leftGain = 1.0 - panNormalized;
  rightGain = panNormalized;
}

// =============================================================================
// Envelope Followers
// =============================================================================

/// Calculate envelope follower coefficient from time constant
/// @param timeMs Time constant in milliseconds
/// @param sampleRate Sample rate in Hz
/// @return Coefficient for exponential envelope follower
inline double envelopeCoefficient(double timeMs, double sampleRate)
{
  return std::exp(-1.0 / (timeMs * 0.001 * sampleRate));
}

/// Calculate envelope follower coefficient (float version)
inline float envelopeCoefficientF(float timeMs, float sampleRate)
{
  return std::exp(-1.0f / (timeMs * 0.001f * sampleRate));
}

/// Apply envelope follower step
/// @param envelope Current envelope value
/// @param input Input sample (typically absolute value)
/// @param attackCoef Attack coefficient (when input > envelope)
/// @param releaseCoef Release coefficient (when input < envelope)
/// @return New envelope value
constexpr double envelopeFollow(double envelope, double input, double attackCoef, double releaseCoef)
{
  if (input > envelope)
  {
    return attackCoef * envelope + (1.0 - attackCoef) * input;
  }
  else
  {
    return releaseCoef * envelope + (1.0 - releaseCoef) * input;
  }
}

/// Apply envelope follower step (float version)
constexpr float envelopeFollowF(float envelope, float input, float attackCoef, float releaseCoef)
{
  if (input > envelope)
  {
    return attackCoef * envelope + (1.0f - attackCoef) * input;
  }
  else
  {
    return releaseCoef * envelope + (1.0f - releaseCoef) * input;
  }
}

// =============================================================================
// Oscillators
// =============================================================================

constexpr double kTwoPi = 6.283185307179586476925286766559;

/// Calculate phase increment for oscillator
/// @param frequency Frequency in Hz
/// @param sampleRate Sample rate in Hz
/// @return Phase increment per sample (radians)
constexpr double phaseIncrement(double frequency, double sampleRate)
{
  return (kTwoPi * frequency) / sampleRate;
}

/// Wrap phase to [0, 2*pi) range
/// @param phase Phase value to wrap
/// @return Wrapped phase
inline double wrapPhase(double phase)
{
  while (phase >= kTwoPi)
  {
    phase -= kTwoPi;
  }
  while (phase < 0.0)
  {
    phase += kTwoPi;
  }
  return phase;
}

/// Generate sine wave sample
/// @param phase Current phase (radians)
/// @return Sine wave sample (-1.0 to 1.0)
inline double sinOsc(double phase)
{
  return std::sin(phase);
}

// =============================================================================
// Compressor Calculations
// =============================================================================

/// Calculate compressor gain reduction
/// @param inputLevel Input level (linear)
/// @param threshold Threshold (linear)
/// @param ratio Compression ratio (1.0 = no compression, inf = limiter)
/// @return Gain multiplier to apply
inline double compressorGain(double inputLevel, double threshold, double ratio)
{
  if (inputLevel <= threshold)
  {
    return 1.0;
  }

  // Calculate in dB domain
  const double inputDb = linearToDb(inputLevel);
  const double thresholdDb = linearToDb(threshold);
  const double excessDb = inputDb - thresholdDb;
  const double reductionDb = excessDb * (1.0 - 1.0 / ratio);

  return dbToLinear(-reductionDb);
}

/// Calculate compressor gain reduction (float version)
inline float compressorGainF(float inputLevel, float threshold, float ratio)
{
  if (inputLevel <= threshold)
  {
    return 1.0f;
  }

  const float inputDb = linearToDbF(inputLevel);
  const float thresholdDb = linearToDbF(threshold);
  const float excessDb = inputDb - thresholdDb;
  const float reductionDb = excessDb * (1.0f - 1.0f / ratio);

  return dbToLinearF(-reductionDb);
}

// =============================================================================
// Interpolation
// =============================================================================

/// Linear interpolation between two values
/// @param a First value
/// @param b Second value
/// @param t Interpolation factor (0.0 = a, 1.0 = b)
/// @return Interpolated value
constexpr double lerp(double a, double b, double t)
{
  return a + t * (b - a);
}

/// Linear interpolation (float version)
constexpr float lerpF(float a, float b, float t)
{
  return a + t * (b - a);
}

// =============================================================================
// Clamping
// =============================================================================

/// Clamp value to range
/// @param value Value to clamp
/// @param minVal Minimum value
/// @param maxVal Maximum value
/// @return Clamped value
constexpr double clamp(double value, double minVal, double maxVal)
{
  if (value < minVal) return minVal;
  if (value > maxVal) return maxVal;
  return value;
}

/// Clamp value to range (float version)
constexpr float clampF(float value, float minVal, float maxVal)
{
  if (value < minVal) return minVal;
  if (value > maxVal) return maxVal;
  return value;
}

// =============================================================================
// MIDI Utilities
// =============================================================================

/// Convert MIDI note number to frequency
/// @param noteNumber MIDI note number (0-127, 60 = middle C)
/// @return Frequency in Hz
inline double midiNoteToFrequency(int noteNumber)
{
  return 440.0 * std::pow(2.0, (noteNumber - 69) / 12.0);
}

/// Convert frequency to MIDI note number
/// @param frequency Frequency in Hz
/// @return MIDI note number (may be fractional for microtonal)
inline double frequencyToMidiNote(double frequency)
{
  return 69.0 + 12.0 * std::log2(frequency / 440.0);
}

/// Convert MIDI velocity (0-127) to normalized amplitude (0.0-1.0)
constexpr double midiVelocityToAmplitude(int velocity)
{
  return static_cast<double>(velocity) / 127.0;
}

}  // namespace mplug::dsp
