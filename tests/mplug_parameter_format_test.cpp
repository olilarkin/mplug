#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <mplug/mplug_parameter_format.h>

#include <cstring>

using namespace mplug;
using Catch::Matchers::WithinRel;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::Equals;
using Catch::Matchers::StartsWith;
using Catch::Matchers::ContainsSubstring;

// =============================================================================
// formatParameterValue Tests
// =============================================================================

TEST_CASE("formatParameterValue formats decibels", "[format][db]")
{
  char buffer[64];

  SECTION("0 dB")
  {
    int written = formatParameterValue(0.0, ParameterUnit::Decibels, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("0.00 dB"));
  }

  SECTION("-6.02 dB")
  {
    int written = formatParameterValue(-6.02, ParameterUnit::Decibels, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("-6.02 dB"));
  }

  SECTION("+12 dB")
  {
    int written = formatParameterValue(12.0, ParameterUnit::Decibels, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("12.00 dB"));
  }
}

TEST_CASE("formatParameterValue formats percent", "[format][percent]")
{
  char buffer[64];

  SECTION("50%")
  {
    int written = formatParameterValue(50.0, ParameterUnit::Percent, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("50.0%"));
  }

  SECTION("100%")
  {
    int written = formatParameterValue(100.0, ParameterUnit::Percent, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("100.0%"));
  }

  SECTION("0%")
  {
    int written = formatParameterValue(0.0, ParameterUnit::Percent, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("0.0%"));
  }
}

TEST_CASE("formatParameterValue formats Hertz", "[format][hz]")
{
  char buffer[64];

  SECTION("440 Hz")
  {
    int written = formatParameterValue(440.0, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("440.0 Hz"));
  }

  SECTION("1000 Hz becomes 1.00 kHz")
  {
    int written = formatParameterValue(1000.0, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("1.00 kHz"));
  }

  SECTION("2500 Hz becomes 2.50 kHz")
  {
    int written = formatParameterValue(2500.0, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("2.50 kHz"));
  }

  SECTION("999 Hz stays in Hz")
  {
    int written = formatParameterValue(999.0, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("999.0 Hz"));
  }
}

TEST_CASE("formatParameterValue formats milliseconds", "[format][time]")
{
  char buffer[64];

  int written = formatParameterValue(10.5, ParameterUnit::Milliseconds, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("10.5 ms"));
}

TEST_CASE("formatParameterValue formats seconds", "[format][time]")
{
  char buffer[64];

  int written = formatParameterValue(1.5, ParameterUnit::Seconds, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("1.50 s"));
}

TEST_CASE("formatParameterValue formats samples", "[format][samples]")
{
  char buffer[64];

  int written = formatParameterValue(256.0, ParameterUnit::Samples, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("256 smp"));
}

TEST_CASE("formatParameterValue formats semitones", "[format][pitch]")
{
  char buffer[64];

  int written = formatParameterValue(12.0, ParameterUnit::Semitones, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("12.0 st"));
}

TEST_CASE("formatParameterValue formats cents", "[format][pitch]")
{
  char buffer[64];

  int written = formatParameterValue(50.0, ParameterUnit::Cents, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("50 ct"));
}

TEST_CASE("formatParameterValue formats octaves", "[format][pitch]")
{
  char buffer[64];

  int written = formatParameterValue(2.0, ParameterUnit::Octaves, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("2.00 oct"));
}

TEST_CASE("formatParameterValue formats pan", "[format][pan]")
{
  char buffer[64];

  SECTION("center")
  {
    int written = formatParameterValue(0.0, ParameterUnit::Pan, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("C"));
  }

  SECTION("full left")
  {
    int written = formatParameterValue(-1.0, ParameterUnit::Pan, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("100L"));
  }

  SECTION("full right")
  {
    int written = formatParameterValue(1.0, ParameterUnit::Pan, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("100R"));
  }

  SECTION("half left")
  {
    int written = formatParameterValue(-0.5, ParameterUnit::Pan, buffer, sizeof(buffer));
    REQUIRE(written > 0);
    REQUIRE_THAT(std::string(buffer), Equals("50L"));
  }
}

TEST_CASE("formatParameterValue formats ratio", "[format][ratio]")
{
  char buffer[64];

  int written = formatParameterValue(4.0, ParameterUnit::Ratio, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("4.0:1"));
}

TEST_CASE("formatParameterValue formats generic", "[format][generic]")
{
  char buffer[64];

  int written = formatParameterValue(3.14, ParameterUnit::Generic, buffer, sizeof(buffer));
  REQUIRE(written > 0);
  REQUIRE_THAT(std::string(buffer), Equals("3.14"));
}

TEST_CASE("formatParameterValue handles null buffer", "[format][error]")
{
  int written = formatParameterValue(0.0, ParameterUnit::Generic, nullptr, 64);
  REQUIRE(written == -1);
}

TEST_CASE("formatParameterValue handles zero buffer size", "[format][error]")
{
  char buffer[64];
  int written = formatParameterValue(0.0, ParameterUnit::Generic, buffer, 0);
  REQUIRE(written == -1);
}

TEST_CASE("formatParameterValue handles small buffer", "[format][error]")
{
  char buffer[4];
  int written = formatParameterValue(12345.67, ParameterUnit::Decibels, buffer, sizeof(buffer));
  // Should return -1 because string doesn't fit
  REQUIRE(written == -1);
}

// =============================================================================
// parseParameterValue Tests
// =============================================================================

TEST_CASE("parseParameterValue parses simple numbers", "[parse][generic]")
{
  double value = 0.0;

  SECTION("integer")
  {
    REQUIRE(parseParameterValue("42", ParameterUnit::Generic, value));
    REQUIRE_THAT(value, WithinRel(42.0, 1e-10));
  }

  SECTION("decimal")
  {
    REQUIRE(parseParameterValue("3.14159", ParameterUnit::Generic, value));
    REQUIRE_THAT(value, WithinRel(3.14159, 1e-10));
  }

  SECTION("negative")
  {
    REQUIRE(parseParameterValue("-20", ParameterUnit::Generic, value));
    REQUIRE_THAT(value, WithinRel(-20.0, 1e-10));
  }

  SECTION("with trailing text")
  {
    REQUIRE(parseParameterValue("12.5 dB", ParameterUnit::Decibels, value));
    REQUIRE_THAT(value, WithinRel(12.5, 1e-10));
  }
}

TEST_CASE("parseParameterValue handles kHz suffix", "[parse][hz]")
{
  double value = 0.0;

  SECTION("lowercase k")
  {
    REQUIRE(parseParameterValue("2.5 kHz", ParameterUnit::Hertz, value));
    REQUIRE_THAT(value, WithinRel(2500.0, 1e-10));
  }

  SECTION("uppercase K")
  {
    REQUIRE(parseParameterValue("1 KHz", ParameterUnit::Hertz, value));
    REQUIRE_THAT(value, WithinRel(1000.0, 1e-10));
  }

  SECTION("just k")
  {
    REQUIRE(parseParameterValue("3k", ParameterUnit::Hertz, value));
    REQUIRE_THAT(value, WithinRel(3000.0, 1e-10));
  }
}

TEST_CASE("parseParameterValue handles Hz without k", "[parse][hz]")
{
  double value = 0.0;

  REQUIRE(parseParameterValue("440 Hz", ParameterUnit::Hertz, value));
  REQUIRE_THAT(value, WithinRel(440.0, 1e-10));
}

TEST_CASE("parseParameterValue handles pan L/R suffix", "[parse][pan]")
{
  double value = 0.0;

  SECTION("left")
  {
    REQUIRE(parseParameterValue("50L", ParameterUnit::Pan, value));
    REQUIRE_THAT(value, WithinRel(-0.5, 1e-10));
  }

  SECTION("right")
  {
    REQUIRE(parseParameterValue("50R", ParameterUnit::Pan, value));
    REQUIRE_THAT(value, WithinRel(0.5, 1e-10));
  }

  SECTION("center")
  {
    REQUIRE(parseParameterValue("C", ParameterUnit::Pan, value));
    REQUIRE_THAT(value, WithinAbs(0.0, 1e-10));
  }

  SECTION("lowercase")
  {
    REQUIRE(parseParameterValue("25l", ParameterUnit::Pan, value));
    REQUIRE_THAT(value, WithinRel(-0.25, 1e-10));
  }
}

TEST_CASE("parseParameterValue handles empty string", "[parse][error]")
{
  double value = 999.0;
  REQUIRE_FALSE(parseParameterValue("", ParameterUnit::Generic, value));
}

TEST_CASE("parseParameterValue handles null string", "[parse][error]")
{
  double value = 999.0;
  REQUIRE_FALSE(parseParameterValue(nullptr, ParameterUnit::Generic, value));
}

TEST_CASE("parseParameterValue handles non-numeric string", "[parse][error]")
{
  double value = 999.0;
  REQUIRE_FALSE(parseParameterValue("abc", ParameterUnit::Generic, value));
}

TEST_CASE("parseParameterValue handles whitespace prefix", "[parse][whitespace]")
{
  double value = 0.0;
  REQUIRE(parseParameterValue("  42", ParameterUnit::Generic, value));
  REQUIRE_THAT(value, WithinRel(42.0, 1e-10));
}

// =============================================================================
// parseAndClampParameterValue Tests
// =============================================================================

TEST_CASE("parseAndClampParameterValue clamps to range", "[parse][clamp]")
{
  double value = 0.0;

  ParameterInfo info = {
    .name = "Gain",
    .shortName = "G",
    .minValue = -60.0,
    .maxValue = 12.0,
    .defaultValue = 0.0,
    .unit = ParameterUnit::Decibels
  };

  SECTION("value in range")
  {
    REQUIRE(parseAndClampParameterValue("0", info, value));
    REQUIRE_THAT(value, WithinRel(0.0, 1e-10));
  }

  SECTION("value below min")
  {
    REQUIRE(parseAndClampParameterValue("-100", info, value));
    REQUIRE_THAT(value, WithinRel(-60.0, 1e-10));  // Clamped to min
  }

  SECTION("value above max")
  {
    REQUIRE(parseAndClampParameterValue("50", info, value));
    REQUIRE_THAT(value, WithinRel(12.0, 1e-10));  // Clamped to max
  }

  SECTION("at min boundary")
  {
    REQUIRE(parseAndClampParameterValue("-60", info, value));
    REQUIRE_THAT(value, WithinRel(-60.0, 1e-10));
  }

  SECTION("at max boundary")
  {
    REQUIRE(parseAndClampParameterValue("12", info, value));
    REQUIRE_THAT(value, WithinRel(12.0, 1e-10));
  }
}

// =============================================================================
// getUnitSuffix Tests
// =============================================================================

TEST_CASE("getUnitSuffix returns correct suffixes", "[suffix]")
{
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Decibels)), Equals("dB"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Percent)), Equals("%"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Hertz)), Equals("Hz"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Milliseconds)), Equals("ms"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Seconds)), Equals("s"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Samples)), Equals("smp"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Semitones)), Equals("st"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Cents)), Equals("ct"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Octaves)), Equals("oct"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Pan)), Equals(""));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Ratio)), Equals(":1"));
  REQUIRE_THAT(std::string(getUnitSuffix(ParameterUnit::Generic)), Equals(""));
}

// =============================================================================
// Round-trip Tests
// =============================================================================

TEST_CASE("format and parse round-trip", "[roundtrip]")
{
  char buffer[64];
  double parsed = 0.0;

  SECTION("decibels")
  {
    double original = -12.5;
    formatParameterValue(original, ParameterUnit::Decibels, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Decibels, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }

  SECTION("percent")
  {
    double original = 75.5;
    formatParameterValue(original, ParameterUnit::Percent, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Percent, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }

  SECTION("hertz below 1kHz")
  {
    double original = 440.0;
    formatParameterValue(original, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Hertz, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }

  SECTION("hertz above 1kHz")
  {
    double original = 2500.0;
    formatParameterValue(original, ParameterUnit::Hertz, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Hertz, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }

  SECTION("milliseconds")
  {
    double original = 50.5;
    formatParameterValue(original, ParameterUnit::Milliseconds, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Milliseconds, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }

  SECTION("ratio")
  {
    double original = 8.0;
    formatParameterValue(original, ParameterUnit::Ratio, buffer, sizeof(buffer));
    REQUIRE(parseParameterValue(buffer, ParameterUnit::Ratio, parsed));
    REQUIRE_THAT(parsed, WithinRel(original, 0.01));
  }
}
