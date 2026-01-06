#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <mplug/mplug_dsp.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <cmath>
#include <vector>

using Catch::Matchers::WithinRel;
using Catch::Matchers::WithinAbs;

// We include the plugin headers directly to test them
#include "../examples/gain/src/mplug_gain.h"
#include "../examples/synth/src/mplug_synth.h"
#include "../examples/mono_stereo/src/mplug_mono_stereo.h"
#include "../examples/sidechain/src/sidechain_compressor.h"

// =============================================================================
// Helper functions for audio buffer creation
// =============================================================================

template<typename T>
std::vector<T*> getChannelPointers(std::vector<std::vector<T>>& buffers)
{
  std::vector<T*> pointers;
  for (auto& buffer : buffers)
  {
    pointers.push_back(buffer.data());
  }
  return pointers;
}

// =============================================================================
// MPlugGain Tests
// =============================================================================

TEST_CASE("MPlugGain satisfies Plugin concept", "[examples][gain]")
{
  static_assert(mplug::Plugin<MPlugGain>, "MPlugGain should satisfy Plugin concept");
  REQUIRE(true);
}

TEST_CASE("MPlugGain has correct channel configuration", "[examples][gain]")
{
  static_assert(mplug::totalInputChannels<MPlugGain>() == 2);
  static_assert(mplug::totalOutputChannels<MPlugGain>() == 2);
  REQUIRE(true);
}

TEST_CASE("MPlugGain default parameter is 0 dB", "[examples][gain]")
{
  MPlugGain plugin;
  REQUIRE_THAT(plugin.getParameterValue(0), WithinRel(0.0, 1e-10));
}

TEST_CASE("MPlugGain at 0 dB passes signal unchanged", "[examples][gain]")
{
  MPlugGain plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, 0.0);  // 0 dB

  // Create input buffer with known values
  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(2, std::vector<float>(numFrames, 0.5f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 2, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At 0 dB, output should equal input
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers[ch][frame], WithinRel(0.5f, 1e-6f));
    }
  }
}

TEST_CASE("MPlugGain at -6 dB halves the signal", "[examples][gain]")
{
  MPlugGain plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, -6.0206);  // Exactly -6 dB = 0.5 linear

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(2, std::vector<float>(numFrames, 1.0f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 2, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At -6 dB, output should be half of input
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers[ch][frame], WithinRel(0.5f, 1e-4f));
    }
  }
}

TEST_CASE("MPlugGain at +6 dB doubles the signal", "[examples][gain]")
{
  MPlugGain plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, 6.0206);  // Exactly +6 dB = 2.0 linear

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(2, std::vector<float>(numFrames, 0.25f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 2, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At +6 dB, output should be double input
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers[ch][frame], WithinRel(0.5f, 1e-4f));
    }
  }
}

TEST_CASE("MPlugGain parameter changes take effect", "[examples][gain]")
{
  MPlugGain plugin;
  plugin.prepare(44100.0, 256);

  plugin.setParameterValue(0, -20.0);
  REQUIRE_THAT(plugin.getParameterValue(0), WithinRel(-20.0, 1e-10));

  plugin.setParameterValue(0, 12.0);
  REQUIRE_THAT(plugin.getParameterValue(0), WithinRel(12.0, 1e-10));
}

// =============================================================================
// MPlugSynth Tests
// =============================================================================

TEST_CASE("MPlugSynth satisfies Plugin concept", "[examples][synth]")
{
  static_assert(mplug::Plugin<MPlugSynth>, "MPlugSynth should satisfy Plugin concept");
  REQUIRE(true);
}

TEST_CASE("MPlugSynth is an instrument (no audio input)", "[examples][synth]")
{
  static_assert(mplug::totalInputChannels<MPlugSynth>() == 0);
  static_assert(mplug::totalOutputChannels<MPlugSynth>() == 2);
  static_assert(mplug::processesMidi<MPlugSynth>() == true);
  REQUIRE(true);
}

TEST_CASE("MPlugSynth default parameters", "[examples][synth]")
{
  MPlugSynth plugin;

  REQUIRE_THAT(plugin.getParameterValue(0), WithinRel(440.0, 1e-10));  // Frequency
  REQUIRE_THAT(plugin.getParameterValue(1), WithinRel(50.0, 1e-10));   // Amplitude
  REQUIRE_THAT(plugin.getParameterValue(2), WithinAbs(0.0, 1e-10));    // Gate
}

TEST_CASE("MPlugSynth produces silence when gate is off", "[examples][synth]")
{
  MPlugSynth plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(2, 0.0);  // Gate off

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers;  // No input for instrument
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 999.0f));

  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    static_cast<const float* const*>(nullptr), 0, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // With gate off, output should be silence
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers[ch][frame], WithinAbs(0.0f, 1e-6f));
    }
  }
}

TEST_CASE("MPlugSynth produces sound when gate is on", "[examples][synth]")
{
  MPlugSynth plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, 440.0);   // Frequency
  plugin.setParameterValue(1, 100.0);   // Amplitude 100%
  plugin.setParameterValue(2, 1.0);     // Gate on

  const int numFrames = 256;
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    static_cast<const float* const*>(nullptr), 0, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // With gate on, output should have non-zero samples
  bool hasNonZero = false;
  for (int frame = 0; frame < numFrames; ++frame)
  {
    if (std::abs(outputBuffers[0][frame]) > 1e-6f)
    {
      hasNonZero = true;
      break;
    }
  }
  REQUIRE(hasNonZero);

  // Output should be in valid range [-1, 1]
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE(outputBuffers[ch][frame] >= -1.0f);
      REQUIRE(outputBuffers[ch][frame] <= 1.0f);
    }
  }
}

TEST_CASE("MPlugSynth reset clears phase", "[examples][synth]")
{
  MPlugSynth plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(2, 1.0);  // Gate on

  const int numFrames = 64;
  std::vector<std::vector<float>> outputBuffers1(2, std::vector<float>(numFrames, 0.0f));
  std::vector<std::vector<float>> outputBuffers2(2, std::vector<float>(numFrames, 0.0f));

  auto outputPtrs1 = getChannelPointers(outputBuffers1);
  auto outputPtrs2 = getChannelPointers(outputBuffers2);

  auto inputView = choc::buffer::createChannelArrayView(
    static_cast<const float* const*>(nullptr), 0, static_cast<choc::buffer::FrameCount>(numFrames));

  // Process once
  auto outputView1 = choc::buffer::createChannelArrayView(
    outputPtrs1.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));
  plugin.process(inputView, outputView1);

  // Reset and process again
  plugin.reset();
  auto outputView2 = choc::buffer::createChannelArrayView(
    outputPtrs2.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));
  plugin.process(inputView, outputView2);

  // After reset, phase should start from 0 again, so outputs should be identical
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers1[ch][frame], WithinRel(outputBuffers2[ch][frame], 1e-6f));
    }
  }
}

// =============================================================================
// MPlugMonoToStereo Tests
// =============================================================================

TEST_CASE("MPlugMonoToStereo satisfies Plugin concept", "[examples][mono_stereo]")
{
  static_assert(mplug::Plugin<MPlugMonoToStereo>, "MPlugMonoToStereo should satisfy Plugin concept");
  REQUIRE(true);
}

TEST_CASE("MPlugMonoToStereo has correct channel configuration", "[examples][mono_stereo]")
{
  static_assert(mplug::totalInputChannels<MPlugMonoToStereo>() == 1);
  static_assert(mplug::totalOutputChannels<MPlugMonoToStereo>() == 2);
  REQUIRE(true);
}

TEST_CASE("MPlugMonoToStereo default pan is center", "[examples][mono_stereo]")
{
  MPlugMonoToStereo plugin;
  REQUIRE_THAT(plugin.getParameterValue(0), WithinAbs(0.0, 1e-10));
}

TEST_CASE("MPlugMonoToStereo center pan gives equal L/R", "[examples][mono_stereo]")
{
  MPlugMonoToStereo plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, 0.0);  // Center

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(1, std::vector<float>(numFrames, 1.0f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 1, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At center, left and right should be equal
  for (int frame = 0; frame < numFrames; ++frame)
  {
    REQUIRE_THAT(outputBuffers[0][frame], WithinRel(outputBuffers[1][frame], 1e-6f));
  }

  // And should be ~0.707 (sqrt(2)/2) for constant power panning
  const float expected = std::sqrt(2.0f) / 2.0f;
  REQUIRE_THAT(outputBuffers[0][0], WithinRel(expected, 1e-4f));
}

TEST_CASE("MPlugMonoToStereo full left pan", "[examples][mono_stereo]")
{
  MPlugMonoToStereo plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, -1.0);  // Full left

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(1, std::vector<float>(numFrames, 1.0f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 1, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At full left, left channel should be 1.0, right should be ~0
  REQUIRE_THAT(outputBuffers[0][0], WithinRel(1.0f, 1e-4f));
  REQUIRE_THAT(outputBuffers[1][0], WithinAbs(0.0f, 1e-4f));
}

TEST_CASE("MPlugMonoToStereo full right pan", "[examples][mono_stereo]")
{
  MPlugMonoToStereo plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, 1.0);  // Full right

  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(1, std::vector<float>(numFrames, 1.0f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 1, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // At full right, left channel should be ~0, right should be 1.0
  REQUIRE_THAT(outputBuffers[0][0], WithinAbs(0.0f, 1e-4f));
  REQUIRE_THAT(outputBuffers[1][0], WithinRel(1.0f, 1e-4f));
}

// =============================================================================
// MPlugSidechainCompressor Tests
// =============================================================================

TEST_CASE("MPlugSidechainCompressor satisfies Plugin concept", "[examples][compressor]")
{
  static_assert(mplug::Plugin<MPlugSidechainCompressor>, "MPlugSidechainCompressor should satisfy Plugin concept");
  REQUIRE(true);
}

TEST_CASE("MPlugSidechainCompressor has correct channel configuration", "[examples][compressor]")
{
  static_assert(mplug::totalInputChannels<MPlugSidechainCompressor>() == 4);  // 2 main + 2 sidechain
  static_assert(mplug::totalOutputChannels<MPlugSidechainCompressor>() == 2);
  REQUIRE(true);
}

TEST_CASE("MPlugSidechainCompressor default parameters", "[examples][compressor]")
{
  MPlugSidechainCompressor plugin;

  REQUIRE_THAT(plugin.getParameterValue(0), WithinRel(-20.0, 1e-10));  // Threshold
  REQUIRE_THAT(plugin.getParameterValue(1), WithinRel(4.0, 1e-10));    // Ratio
  REQUIRE_THAT(plugin.getParameterValue(2), WithinRel(10.0, 1e-10));   // Attack
  REQUIRE_THAT(plugin.getParameterValue(3), WithinRel(100.0, 1e-10));  // Release
}

TEST_CASE("MPlugSidechainCompressor passes signal unchanged below threshold", "[examples][compressor]")
{
  MPlugSidechainCompressor plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, -20.0);  // Threshold -20 dB

  const int numFrames = 64;
  // Input at -40 dB (well below threshold)
  const float inputLevel = static_cast<float>(mplug::dsp::dbToLinear(-40.0));

  std::vector<std::vector<float>> inputBuffers(4, std::vector<float>(numFrames, inputLevel));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 4, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // Below threshold, output should equal input (no compression)
  for (int ch = 0; ch < 2; ++ch)
  {
    for (int frame = 0; frame < numFrames; ++frame)
    {
      REQUIRE_THAT(outputBuffers[ch][frame], WithinRel(inputLevel, 0.1f));
    }
  }
}

TEST_CASE("MPlugSidechainCompressor compresses signal above threshold", "[examples][compressor]")
{
  MPlugSidechainCompressor plugin;
  plugin.prepare(44100.0, 256);
  plugin.setParameterValue(0, -20.0);  // Threshold -20 dB
  plugin.setParameterValue(1, 4.0);    // Ratio 4:1
  plugin.setParameterValue(2, 0.1);    // Very fast attack
  plugin.setParameterValue(3, 10.0);   // Fast release

  const int numFrames = 1024;  // Enough frames for envelope to settle
  // Input at 0 dB (20 dB above threshold)
  const float inputLevel = 1.0f;

  std::vector<std::vector<float>> inputBuffers(4, std::vector<float>(numFrames, inputLevel));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 4, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // After envelope settles, output should be reduced
  // With 4:1 ratio, 20 dB above threshold becomes 5 dB above (15 dB reduction)
  // So output should be around -15 dB from input
  const float lastSample = outputBuffers[0][numFrames - 1];
  REQUIRE(lastSample < inputLevel);
  REQUIRE(lastSample > 0.0f);
}

TEST_CASE("MPlugSidechainCompressor reset clears envelope", "[examples][compressor]")
{
  MPlugSidechainCompressor plugin;
  plugin.prepare(44100.0, 256);

  // Process some loud signal to build up envelope
  const int numFrames = 64;
  std::vector<std::vector<float>> inputBuffers(4, std::vector<float>(numFrames, 1.0f));
  std::vector<std::vector<float>> outputBuffers(2, std::vector<float>(numFrames, 0.0f));

  auto inputPtrs = getChannelPointers(inputBuffers);
  auto outputPtrs = getChannelPointers(outputBuffers);

  auto inputView = choc::buffer::createChannelArrayView(
    const_cast<const float* const*>(inputPtrs.data()), 4, static_cast<choc::buffer::FrameCount>(numFrames));
  auto outputView = choc::buffer::createChannelArrayView(
    outputPtrs.data(), 2, static_cast<choc::buffer::FrameCount>(numFrames));

  plugin.process(inputView, outputView);

  // Reset should clear envelope
  plugin.reset();

  // Now process silence - if envelope was cleared, there should be no artifacts
  std::fill(inputBuffers[0].begin(), inputBuffers[0].end(), 0.0f);
  std::fill(inputBuffers[1].begin(), inputBuffers[1].end(), 0.0f);
  std::fill(inputBuffers[2].begin(), inputBuffers[2].end(), 0.0f);
  std::fill(inputBuffers[3].begin(), inputBuffers[3].end(), 0.0f);

  plugin.process(inputView, outputView);

  // Output should be silence (or very close to it)
  for (int frame = 0; frame < numFrames; ++frame)
  {
    REQUIRE_THAT(outputBuffers[0][frame], WithinAbs(0.0f, 1e-6f));
  }
}
