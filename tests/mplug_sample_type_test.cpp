#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_types.h>

#include <choc/audio/choc_SampleBuffers.h>

#include <type_traits>

// Include existing example plugins
#include "mplug_gain.h"

// --- Test: Default SampleType is float ---

static_assert(std::is_same_v<mplug::SampleTypeOf<MPlugGain>, float>,
              "Default SampleType should be float");

// --- Minimal double-precision plugin ---

class TestDoublePlugin
{
public:
  using SampleType = double;

  static constexpr std::string_view name() { return "TestDouble"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"In", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Out", 2}; }
  static constexpr std::size_t parameterCount() { return 1; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t)
  {
    return {.name = "Gain", .minValue = 0.0, .maxValue = 1.0, .defaultValue = 0.5};
  }

  void prepare(double, int) {}
  void reset() {}

  void process(mplug::AudioInputs<double> input, mplug::AudioOutputs<double> output) noexcept
  {
    const auto channels = std::min(input.getNumChannels(), output.getNumChannels());
    const auto frames = std::min(input.getNumFrames(), output.getNumFrames());

    for (choc::buffer::ChannelCount ch = 0; ch < channels; ++ch)
    {
      for (choc::buffer::FrameCount f = 0; f < frames; ++f)
      {
        output.getSample(ch, f) = input.getSample(ch, f) * mGain;
      }
    }
  }

  double getParameterValue(std::size_t) const { return mGain; }
  void setParameterValue(std::size_t, double value) { mGain = value; }

private:
  double mGain = 0.5;
};

// --- Static assertions ---

static_assert(std::is_same_v<mplug::SampleTypeOf<TestDoublePlugin>, double>,
              "TestDoublePlugin SampleType should be double");

static_assert(mplug::Plugin<TestDoublePlugin>,
              "TestDoublePlugin must satisfy the Plugin concept");

static_assert(mplug::Plugin<MPlugGain>,
              "MPlugGain must still satisfy the Plugin concept");

// --- Runtime tests ---

TEST_CASE("Double plugin processes audio correctly", "[sample_type]")
{
  TestDoublePlugin plugin;
  plugin.prepare(44100.0, 64);
  plugin.setParameterValue(0, 0.75);

  // Create double-precision buffers
  choc::buffer::ChannelArrayBuffer<double> inputBuffer(2, 64);
  choc::buffer::ChannelArrayBuffer<double> outputBuffer(2, 64);

  // Fill input with a known signal
  for (choc::buffer::ChannelCount ch = 0; ch < 2; ++ch)
  {
    for (choc::buffer::FrameCount f = 0; f < 64; ++f)
    {
      inputBuffer.getSample(ch, f) = 1.0;
    }
  }

  outputBuffer.clear();

  // Process
  auto inputView = inputBuffer.getView();
  auto outputView = outputBuffer.getView();

  // Create const view for input
  auto constInputView = choc::buffer::createChannelArrayView(
    inputView.data.channels, inputView.getNumChannels(), inputView.getNumFrames());

  plugin.process(constInputView, outputView);

  // Verify output = input * 0.75
  for (choc::buffer::ChannelCount ch = 0; ch < 2; ++ch)
  {
    for (choc::buffer::FrameCount f = 0; f < 64; ++f)
    {
      REQUIRE_THAT(outputBuffer.getSample(ch, f), Catch::Matchers::WithinRel(0.75, 1e-10));
    }
  }
}

TEST_CASE("Float plugin still works with default SampleType", "[sample_type]")
{
  MPlugGain plugin;
  plugin.prepare(44100.0, 64);

  // Create float buffers
  choc::buffer::ChannelArrayBuffer<float> inputBuffer(2, 64);
  choc::buffer::ChannelArrayBuffer<float> outputBuffer(2, 64);

  // Fill input
  for (choc::buffer::ChannelCount ch = 0; ch < 2; ++ch)
  {
    for (choc::buffer::FrameCount f = 0; f < 64; ++f)
    {
      inputBuffer.getSample(ch, f) = 1.0f;
    }
  }

  outputBuffer.clear();

  auto inputView = inputBuffer.getView();
  auto outputView = outputBuffer.getView();

  auto constInputView = choc::buffer::createChannelArrayView(
    inputView.data.channels, inputView.getNumChannels(), inputView.getNumFrames());

  plugin.process(constInputView, outputView);

  // Output should be non-zero (gain is applied)
  bool hasNonZero = false;
  for (choc::buffer::FrameCount f = 0; f < 64; ++f)
  {
    if (outputBuffer.getSample(0, f) != 0.0f)
    {
      hasNonZero = true;
      break;
    }
  }
  REQUIRE(hasNonZero);
}

TEST_CASE("SampleTypeOf defaults to float for plugins without SampleType", "[sample_type]")
{
  // Already checked via static_assert, but explicit runtime test for clarity
  REQUIRE(std::is_same_v<mplug::SampleTypeOf<MPlugGain>, float>);
}

TEST_CASE("SampleTypeOf detects double for plugins with SampleType = double", "[sample_type]")
{
  REQUIRE(std::is_same_v<mplug::SampleTypeOf<TestDoublePlugin>, double>);
}
