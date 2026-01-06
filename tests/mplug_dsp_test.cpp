#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mplug/mplug_dsp.h>

using namespace mplug::dsp;
using Catch::Matchers::WithinRel;
using Catch::Matchers::WithinAbs;

// =============================================================================
// Decibel Conversion Tests
// =============================================================================

TEST_CASE("dbToLinear converts 0 dB to 1.0", "[dsp][db]")
{
  REQUIRE_THAT(dbToLinear(0.0), WithinRel(1.0, 1e-10));
}

TEST_CASE("dbToLinear converts -6 dB to ~0.5", "[dsp][db]")
{
  // -6.0206 dB is exactly 0.5
  REQUIRE_THAT(dbToLinear(-6.0206), WithinRel(0.5, 1e-4));
}

TEST_CASE("dbToLinear converts -20 dB to 0.1", "[dsp][db]")
{
  REQUIRE_THAT(dbToLinear(-20.0), WithinRel(0.1, 1e-10));
}

TEST_CASE("dbToLinear converts -60 dB to 0.001", "[dsp][db]")
{
  REQUIRE_THAT(dbToLinear(-60.0), WithinRel(0.001, 1e-10));
}

TEST_CASE("dbToLinear converts +6 dB to ~2.0", "[dsp][db]")
{
  // +6.0206 dB is exactly 2.0
  REQUIRE_THAT(dbToLinear(6.0206), WithinRel(2.0, 1e-4));
}

TEST_CASE("dbToLinear converts +12 dB to ~4.0", "[dsp][db]")
{
  REQUIRE_THAT(dbToLinear(12.0), WithinRel(3.981, 1e-3));
}

TEST_CASE("linearToDb converts 1.0 to 0 dB", "[dsp][db]")
{
  REQUIRE_THAT(linearToDb(1.0), WithinRel(0.0, 1e-10));
}

TEST_CASE("linearToDb converts 0.5 to ~-6 dB", "[dsp][db]")
{
  REQUIRE_THAT(linearToDb(0.5), WithinRel(-6.0206, 1e-3));
}

TEST_CASE("linearToDb converts 0.1 to -20 dB", "[dsp][db]")
{
  REQUIRE_THAT(linearToDb(0.1), WithinRel(-20.0, 1e-10));
}

TEST_CASE("linearToDb converts 2.0 to ~+6 dB", "[dsp][db]")
{
  REQUIRE_THAT(linearToDb(2.0), WithinRel(6.0206, 1e-3));
}

TEST_CASE("dbToLinear and linearToDb are inverses", "[dsp][db]")
{
  for (double dB = -60.0; dB <= 12.0; dB += 1.0)
  {
    const double linear = dbToLinear(dB);
    const double roundTrip = linearToDb(linear);
    REQUIRE_THAT(roundTrip, WithinRel(dB, 1e-10));
  }
}

TEST_CASE("dbToLinearF matches dbToLinear", "[dsp][db]")
{
  REQUIRE_THAT(static_cast<double>(dbToLinearF(0.0f)), WithinRel(1.0, 1e-6));
  REQUIRE_THAT(static_cast<double>(dbToLinearF(-20.0f)), WithinRel(0.1, 1e-6));
}

// =============================================================================
// Panning Tests
// =============================================================================

TEST_CASE("constantPowerPan center position gives equal gains", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  constantPowerPan(0.0, left, right);

  // At center, both should be cos(pi/4) = sin(pi/4) = sqrt(2)/2
  const double expected = std::sqrt(2.0) / 2.0;
  REQUIRE_THAT(left, WithinRel(expected, 1e-10));
  REQUIRE_THAT(right, WithinRel(expected, 1e-10));
}

TEST_CASE("constantPowerPan full left gives left=1, right=0", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  constantPowerPan(-1.0, left, right);

  REQUIRE_THAT(left, WithinRel(1.0, 1e-10));
  REQUIRE_THAT(right, WithinAbs(0.0, 1e-10));
}

TEST_CASE("constantPowerPan full right gives left=0, right=1", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  constantPowerPan(1.0, left, right);

  REQUIRE_THAT(left, WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(right, WithinRel(1.0, 1e-10));
}

TEST_CASE("constantPowerPan maintains constant power", "[dsp][pan]")
{
  // At any pan position, left^2 + right^2 should equal 1
  for (double pan = -1.0; pan <= 1.0; pan += 0.1)
  {
    double left = 0.0;
    double right = 0.0;
    constantPowerPan(pan, left, right);

    const double power = left * left + right * right;
    REQUIRE_THAT(power, WithinRel(1.0, 1e-10));
  }
}

TEST_CASE("linearPan center position gives equal gains", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  linearPan(0.0, left, right);

  REQUIRE_THAT(left, WithinRel(0.5, 1e-10));
  REQUIRE_THAT(right, WithinRel(0.5, 1e-10));
}

TEST_CASE("linearPan full left gives left=1, right=0", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  linearPan(-1.0, left, right);

  REQUIRE_THAT(left, WithinRel(1.0, 1e-10));
  REQUIRE_THAT(right, WithinAbs(0.0, 1e-10));
}

TEST_CASE("linearPan full right gives left=0, right=1", "[dsp][pan]")
{
  double left = 0.0;
  double right = 0.0;
  linearPan(1.0, left, right);

  REQUIRE_THAT(left, WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(right, WithinRel(1.0, 1e-10));
}

// =============================================================================
// Envelope Follower Tests
// =============================================================================

TEST_CASE("envelopeCoefficient calculates correct value", "[dsp][envelope]")
{
  // At 44100 Hz, 10ms attack should give a specific coefficient
  const double coef = envelopeCoefficient(10.0, 44100.0);

  // exp(-1 / (0.01 * 44100)) = exp(-1/441) = 0.9977...
  const double expected = std::exp(-1.0 / 441.0);
  REQUIRE_THAT(coef, WithinRel(expected, 1e-10));
}

TEST_CASE("envelopeCoefficient larger time gives higher coefficient", "[dsp][envelope]")
{
  const double coef10ms = envelopeCoefficient(10.0, 44100.0);
  const double coef100ms = envelopeCoefficient(100.0, 44100.0);

  // Longer time constant means slower response, higher coefficient
  REQUIRE(coef100ms > coef10ms);
}

TEST_CASE("envelopeFollow attacks when input exceeds envelope", "[dsp][envelope]")
{
  const double attackCoef = 0.9;
  const double releaseCoef = 0.99;
  double envelope = 0.0;

  // Apply a sudden input
  envelope = envelopeFollow(envelope, 1.0, attackCoef, releaseCoef);

  // Should have increased towards 1.0
  REQUIRE(envelope > 0.0);
  REQUIRE(envelope < 1.0);
  REQUIRE_THAT(envelope, WithinRel(0.1, 1e-10));  // (1-0.9)*1.0 = 0.1
}

TEST_CASE("envelopeFollow releases when input below envelope", "[dsp][envelope]")
{
  const double attackCoef = 0.9;
  const double releaseCoef = 0.99;
  double envelope = 1.0;

  // Apply zero input
  envelope = envelopeFollow(envelope, 0.0, attackCoef, releaseCoef);

  // Should have decreased towards 0.0
  REQUIRE(envelope < 1.0);
  REQUIRE(envelope > 0.0);
  REQUIRE_THAT(envelope, WithinRel(0.99, 1e-10));  // 0.99*1.0 + 0.01*0.0 = 0.99
}

TEST_CASE("envelopeFollow converges to input over time", "[dsp][envelope]")
{
  const double attackCoef = 0.9;
  const double releaseCoef = 0.9;
  double envelope = 0.0;
  const double target = 0.5;

  // Run for many samples
  for (int i = 0; i < 1000; ++i)
  {
    envelope = envelopeFollow(envelope, target, attackCoef, releaseCoef);
  }

  // Should have converged close to target
  REQUIRE_THAT(envelope, WithinRel(target, 1e-3));
}

// =============================================================================
// Oscillator Tests
// =============================================================================

TEST_CASE("phaseIncrement calculates correct value for 440 Hz", "[dsp][osc]")
{
  const double inc = phaseIncrement(440.0, 44100.0);

  // 2*pi * 440 / 44100
  const double expected = kTwoPi * 440.0 / 44100.0;
  REQUIRE_THAT(inc, WithinRel(expected, 1e-10));
}

TEST_CASE("phaseIncrement doubles with frequency", "[dsp][osc]")
{
  const double inc440 = phaseIncrement(440.0, 44100.0);
  const double inc880 = phaseIncrement(880.0, 44100.0);

  REQUIRE_THAT(inc880, WithinRel(2.0 * inc440, 1e-10));
}

TEST_CASE("phaseIncrement halves with sample rate", "[dsp][osc]")
{
  const double inc44100 = phaseIncrement(440.0, 44100.0);
  const double inc88200 = phaseIncrement(440.0, 88200.0);

  REQUIRE_THAT(inc88200, WithinRel(0.5 * inc44100, 1e-10));
}

TEST_CASE("wrapPhase keeps phase in [0, 2pi)", "[dsp][osc]")
{
  REQUIRE_THAT(wrapPhase(0.0), WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(wrapPhase(kTwoPi), WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(wrapPhase(kTwoPi * 2), WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(wrapPhase(kTwoPi + 1.0), WithinRel(1.0, 1e-10));
}

TEST_CASE("wrapPhase handles negative phase", "[dsp][osc]")
{
  const double wrapped = wrapPhase(-1.0);
  REQUIRE(wrapped >= 0.0);
  REQUIRE(wrapped < kTwoPi);
  REQUIRE_THAT(wrapped, WithinRel(kTwoPi - 1.0, 1e-10));
}

TEST_CASE("sinOsc produces correct values", "[dsp][osc]")
{
  REQUIRE_THAT(sinOsc(0.0), WithinAbs(0.0, 1e-10));
  REQUIRE_THAT(sinOsc(kTwoPi / 4), WithinRel(1.0, 1e-10));   // pi/2 -> 1
  REQUIRE_THAT(sinOsc(kTwoPi / 2), WithinAbs(0.0, 1e-10));   // pi -> 0
  REQUIRE_THAT(sinOsc(3 * kTwoPi / 4), WithinRel(-1.0, 1e-10)); // 3pi/2 -> -1
}

// =============================================================================
// Compressor Tests
// =============================================================================

TEST_CASE("compressorGain returns 1.0 below threshold", "[dsp][comp]")
{
  const double gain = compressorGain(0.1, 0.5, 4.0);
  REQUIRE_THAT(gain, WithinRel(1.0, 1e-10));
}

TEST_CASE("compressorGain returns 1.0 at threshold", "[dsp][comp]")
{
  const double gain = compressorGain(0.5, 0.5, 4.0);
  REQUIRE_THAT(gain, WithinRel(1.0, 1e-10));
}

TEST_CASE("compressorGain reduces gain above threshold", "[dsp][comp]")
{
  const double gain = compressorGain(1.0, 0.5, 4.0);
  REQUIRE(gain < 1.0);
  REQUIRE(gain > 0.0);
}

TEST_CASE("compressorGain higher ratio means more reduction", "[dsp][comp]")
{
  const double gain4to1 = compressorGain(1.0, 0.25, 4.0);
  const double gain8to1 = compressorGain(1.0, 0.25, 8.0);

  REQUIRE(gain8to1 < gain4to1);
}

TEST_CASE("compressorGain ratio 1:1 means no compression", "[dsp][comp]")
{
  const double gain = compressorGain(1.0, 0.5, 1.0);
  REQUIRE_THAT(gain, WithinRel(1.0, 1e-10));
}

TEST_CASE("compressorGain very high ratio approaches limiter", "[dsp][comp]")
{
  // With very high ratio, output should be close to threshold
  const double threshold = 0.5;
  const double input = 1.0;
  const double gain = compressorGain(input, threshold, 100.0);

  // After compression, output = input * gain
  // For a limiter, output should be close to threshold
  const double output = input * gain;
  REQUIRE_THAT(output, WithinRel(threshold, 0.02));  // Within 2% of threshold
}

// =============================================================================
// Interpolation Tests
// =============================================================================

TEST_CASE("lerp at t=0 returns a", "[dsp][interp]")
{
  REQUIRE_THAT(lerp(10.0, 20.0, 0.0), WithinRel(10.0, 1e-10));
}

TEST_CASE("lerp at t=1 returns b", "[dsp][interp]")
{
  REQUIRE_THAT(lerp(10.0, 20.0, 1.0), WithinRel(20.0, 1e-10));
}

TEST_CASE("lerp at t=0.5 returns midpoint", "[dsp][interp]")
{
  REQUIRE_THAT(lerp(10.0, 20.0, 0.5), WithinRel(15.0, 1e-10));
}

TEST_CASE("lerp works with negative values", "[dsp][interp]")
{
  REQUIRE_THAT(lerp(-10.0, 10.0, 0.5), WithinAbs(0.0, 1e-10));
}

// =============================================================================
// Clamping Tests
// =============================================================================

TEST_CASE("clamp returns value when in range", "[dsp][clamp]")
{
  REQUIRE_THAT(clamp(5.0, 0.0, 10.0), WithinRel(5.0, 1e-10));
}

TEST_CASE("clamp returns min when below range", "[dsp][clamp]")
{
  REQUIRE_THAT(clamp(-5.0, 0.0, 10.0), WithinRel(0.0, 1e-10));
}

TEST_CASE("clamp returns max when above range", "[dsp][clamp]")
{
  REQUIRE_THAT(clamp(15.0, 0.0, 10.0), WithinRel(10.0, 1e-10));
}

TEST_CASE("clamp returns min when equal to min", "[dsp][clamp]")
{
  REQUIRE_THAT(clamp(0.0, 0.0, 10.0), WithinRel(0.0, 1e-10));
}

TEST_CASE("clamp returns max when equal to max", "[dsp][clamp]")
{
  REQUIRE_THAT(clamp(10.0, 0.0, 10.0), WithinRel(10.0, 1e-10));
}

// =============================================================================
// MIDI Utilities Tests
// =============================================================================

TEST_CASE("midiNoteToFrequency converts A4 (69) to 440 Hz", "[dsp][midi]")
{
  REQUIRE_THAT(midiNoteToFrequency(69), WithinRel(440.0, 1e-10));
}

TEST_CASE("midiNoteToFrequency converts middle C (60) to ~261.63 Hz", "[dsp][midi]")
{
  REQUIRE_THAT(midiNoteToFrequency(60), WithinRel(261.6256, 1e-4));
}

TEST_CASE("midiNoteToFrequency octave doubles frequency", "[dsp][midi]")
{
  const double freq60 = midiNoteToFrequency(60);
  const double freq72 = midiNoteToFrequency(72);  // One octave up

  REQUIRE_THAT(freq72, WithinRel(2.0 * freq60, 1e-10));
}

TEST_CASE("midiNoteToFrequency converts A3 (57) to 220 Hz", "[dsp][midi]")
{
  REQUIRE_THAT(midiNoteToFrequency(57), WithinRel(220.0, 1e-10));
}

TEST_CASE("frequencyToMidiNote converts 440 Hz to 69", "[dsp][midi]")
{
  REQUIRE_THAT(frequencyToMidiNote(440.0), WithinRel(69.0, 1e-10));
}

TEST_CASE("frequencyToMidiNote and midiNoteToFrequency are inverses", "[dsp][midi]")
{
  for (int note = 0; note <= 127; ++note)
  {
    const double freq = midiNoteToFrequency(note);
    const double roundTrip = frequencyToMidiNote(freq);
    REQUIRE_THAT(roundTrip, WithinRel(static_cast<double>(note), 1e-10));
  }
}

TEST_CASE("midiVelocityToAmplitude converts 127 to 1.0", "[dsp][midi]")
{
  REQUIRE_THAT(midiVelocityToAmplitude(127), WithinRel(1.0, 1e-10));
}

TEST_CASE("midiVelocityToAmplitude converts 0 to 0.0", "[dsp][midi]")
{
  REQUIRE_THAT(midiVelocityToAmplitude(0), WithinAbs(0.0, 1e-10));
}

TEST_CASE("midiVelocityToAmplitude converts 64 to ~0.5", "[dsp][midi]")
{
  REQUIRE_THAT(midiVelocityToAmplitude(64), WithinRel(64.0 / 127.0, 1e-10));
}
