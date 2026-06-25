#include <catch2/catch_test_macros.hpp>
#include <mplug/mplug_state.h>

#include "mplug_gain.h"

#include <cstring>
#include <string>

// Minimal plugin for testing params-only state (Layer 2, no custom data)
class TestParamsPlugin
{
public:
  static constexpr std::string_view name() { return "TestParams"; }
  static constexpr std::size_t inputBusCount() { return 1; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {"In", 2}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Out", 2}; }
  static constexpr std::size_t parameterCount() { return 3; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    constexpr mplug::ParameterInfo sParams[] = {
      {.name = "A", .minValue = 0.0, .maxValue = 1.0, .defaultValue = 0.5},
      {.name = "B", .minValue = -10.0, .maxValue = 10.0, .defaultValue = 0.0},
      {.name = "C", .minValue = 0.0, .maxValue = 100.0, .defaultValue = 50.0},
    };
    return sParams[index];
  }

  void prepare(double, int) {}
  void reset() {}
  void process(mplug::AudioInputsView, mplug::AudioOutputsView) noexcept {}

  double getParameterValue(std::size_t index) const { return mValues[index]; }
  void setParameterValue(std::size_t index, double value) { mValues[index] = value; }

  double mValues[3] = {0.5, 0.0, 50.0};
};

static_assert(mplug::Plugin<TestParamsPlugin>);
static_assert(!mplug::hasRawState<TestParamsPlugin>());
static_assert(!mplug::hasCustomState<TestParamsPlugin>());

// Plugin with custom state (Layer 2 + custom data)
class TestCustomPlugin
{
public:
  static constexpr std::string_view name() { return "TestCustom"; }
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
  void process(mplug::AudioInputsView, mplug::AudioOutputsView) noexcept {}

  double getParameterValue(std::size_t) const { return mGain; }
  void setParameterValue(std::size_t, double value) { mGain = value; }

  choc::value::Value saveCustomState() const
  {
    return choc::value::createObject("",
      "preset", mPresetName,
      "version", static_cast<int32_t>(mVersion));
  }

  void loadCustomState(const choc::value::ValueView& state)
  {
    if (state.hasObjectMember("preset"))
    {
      mPresetName = std::string(state["preset"].get<std::string_view>());
    }
    if (state.hasObjectMember("version"))
    {
      mVersion = state["version"].get<int32_t>();
    }
  }

  double mGain = 0.5;
  std::string mPresetName = "Default";
  int mVersion = 1;
};

static_assert(mplug::Plugin<TestCustomPlugin>);
static_assert(!mplug::hasRawState<TestCustomPlugin>());
static_assert(mplug::hasCustomState<TestCustomPlugin>());

// Plugin with raw state override (Layer 1)
class TestRawPlugin
{
public:
  static constexpr std::string_view name() { return "TestRaw"; }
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
  void process(mplug::AudioInputsView, mplug::AudioOutputsView) noexcept {}

  double getParameterValue(std::size_t) const { return mGain; }
  void setParameterValue(std::size_t, double value) { mGain = value; }

  std::vector<uint8_t> saveState() const
  {
    // Custom binary: just the raw bytes of the double
    std::vector<uint8_t> result(sizeof(double));
    std::memcpy(result.data(), &mGain, sizeof(double));
    return result;
  }

  bool loadState(const uint8_t* data, std::size_t size)
  {
    if (size != sizeof(double))
    {
      return false;
    }
    std::memcpy(&mGain, data, sizeof(double));
    return true;
  }

  double mGain = 0.5;
};

static_assert(mplug::Plugin<TestRawPlugin>);
static_assert(mplug::hasRawState<TestRawPlugin>());

// --- Tests ---

TEST_CASE("Params-only round-trip", "[state]")
{
  TestParamsPlugin source;
  source.mValues[0] = 0.75;
  source.mValues[1] = -3.5;
  source.mValues[2] = 99.0;

  auto blob = mplug::serializeState(source);
  REQUIRE(!blob.empty());

  TestParamsPlugin target;
  REQUIRE(mplug::deserializeState(target, blob.data(), blob.size()));
  REQUIRE(target.mValues[0] == 0.75);
  REQUIRE(target.mValues[1] == -3.5);
  REQUIRE(target.mValues[2] == 99.0);
}

TEST_CASE("Custom state round-trip", "[state]")
{
  TestCustomPlugin source;
  source.mGain = 0.8;
  source.mPresetName = "My Preset";
  source.mVersion = 42;

  auto blob = mplug::serializeState(source);
  REQUIRE(!blob.empty());

  TestCustomPlugin target;
  REQUIRE(mplug::deserializeState(target, blob.data(), blob.size()));
  REQUIRE(target.mGain == 0.8);
  REQUIRE(target.mPresetName == "My Preset");
  REQUIRE(target.mVersion == 42);
}

TEST_CASE("Raw override round-trip", "[state]")
{
  TestRawPlugin source;
  source.mGain = 0.123;

  auto blob = mplug::serializeState(source);
  REQUIRE(blob.size() == sizeof(double));

  TestRawPlugin target;
  REQUIRE(mplug::deserializeState(target, blob.data(), blob.size()));
  REQUIRE(target.mGain == 0.123);
}

TEST_CASE("Corrupted data recovery", "[state]")
{
  TestParamsPlugin plugin;

  SECTION("null data")
  {
    REQUIRE_FALSE(mplug::deserializeState(plugin, nullptr, 0));
  }

  SECTION("empty data")
  {
    uint8_t dummy = 0;
    REQUIRE_FALSE(mplug::deserializeState(plugin, &dummy, 0));
  }

  SECTION("garbage data")
  {
    uint8_t garbage[] = {0xFF, 0xFE, 0xFD, 0xFC};
    REQUIRE_FALSE(mplug::deserializeState(plugin, garbage, sizeof(garbage)));
  }

  SECTION("truncated data")
  {
    auto blob = mplug::serializeState(plugin);
    REQUIRE_FALSE(mplug::deserializeState(plugin, blob.data(), blob.size() / 2));
  }
}

TEST_CASE("Raw override rejects wrong size", "[state]")
{
  TestRawPlugin plugin;
  uint8_t tooSmall[] = {0x01, 0x02};
  REQUIRE_FALSE(mplug::deserializeState(plugin, tooSmall, sizeof(tooSmall)));
}

TEST_CASE("MPlugGain state round-trip", "[state]")
{
  MPlugGain source;
  source.setParameterValue(0, -12.5);

  auto blob = mplug::serializeState(source);
  REQUIRE(!blob.empty());

  MPlugGain target;
  REQUIRE(target.getParameterValue(0) == 0.0); // default
  REQUIRE(mplug::deserializeState(target, blob.data(), blob.size()));
  REQUIRE(target.getParameterValue(0) == -12.5);
}

TEST_CASE("MPlugGain state preserves default value", "[state]")
{
  MPlugGain source; // default gain = 0 dB

  auto blob = mplug::serializeState(source);

  MPlugGain target;
  target.setParameterValue(0, 6.0); // change it first
  REQUIRE(mplug::deserializeState(target, blob.data(), blob.size()));
  REQUIRE(target.getParameterValue(0) == 0.0); // restored to default
}
