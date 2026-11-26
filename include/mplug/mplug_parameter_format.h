#pragma once

#include "mplug_types.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace mplug
{

/// Whether a formatted parameter value carries its unit label.
/// Hosts that draw the unit themselves (AudioUnit, VST3) want the bare value;
/// everything else (CLAP, WCLAP, standalone UI, Max) wants the full readout.
enum class UnitLabel
{
  Include,
  Omit
};

/// Get unit suffix string for a parameter unit
/// @param unit The parameter unit
/// @return The unit suffix string (e.g., "dB", "%", "Hz")
constexpr const char* getUnitSuffix(ParameterUnit unit)
{
  switch (unit)
  {
    case ParameterUnit::Decibels:     return "dB";
    case ParameterUnit::Percent:      return "%";
    case ParameterUnit::Hertz:        return "Hz";
    case ParameterUnit::Milliseconds: return "ms";
    case ParameterUnit::Seconds:      return "s";
    case ParameterUnit::Samples:      return "smp";
    case ParameterUnit::Semitones:    return "st";
    case ParameterUnit::Cents:        return "ct";
    case ParameterUnit::Octaves:      return "oct";
    case ParameterUnit::Pan:          return "";
    case ParameterUnit::Ratio:        return ":1";
    case ParameterUnit::Generic:
    default:                          return "";
  }
}

/// Separator between the number and the unit suffix ("12.0 dB" but "50.0%" and "4.0:1").
constexpr const char* getUnitSeparator(ParameterUnit unit)
{
  return (unit == ParameterUnit::Percent || unit == ParameterUnit::Ratio) ? "" : " ";
}

/// Decimal places shown for a parameter: none for stepped parameters, otherwise per unit.
constexpr int displayPrecision(const ParameterInfo& info)
{
  return info.isStepped() ? 0 : displayPrecision(info.unit);
}

namespace detail
{

/// Write a formatted, null-terminated string into a fixed buffer without allocating.
/// @return Characters written (excluding the terminator), or -1 if the buffer is empty or too small.
template<typename... Args>
int formatInto(std::span<char> buffer, std::format_string<Args...> format, Args&&... args)
{
  if (buffer.empty())
  {
    return -1;
  }

  const auto capacity = static_cast<std::ptrdiff_t>(buffer.size() - 1);
  const auto result = std::format_to_n(buffer.data(), capacity, format, std::forward<Args>(args)...);
  *result.out = '\0';
  return result.size <= capacity ? static_cast<int>(result.size) : -1;
}

/// Round to the given number of decimals, halves away from zero, and never return -0.
/// Rounding explicitly (rather than leaving it to the formatter, which rounds ties to even)
/// keeps readouts identical to the web UIs, which mirror this with Math.round on the magnitude.
inline double roundForDisplay(double value, int precision)
{
  const double scale = std::pow(10.0, precision);
  const double scaled = std::abs(value) * scale;
  if (!std::isfinite(scaled))
  {
    return value;
  }
  const double rounded = std::copysign(std::round(scaled) / scale, value);
  return rounded == 0.0 ? 0.0 : rounded;
}

/// Format a plain value with the given precision, adding the unit label if requested.
inline int formatNumber(double value, ParameterUnit unit, int precision, std::span<char> buffer, UnitLabel label)
{
  if (unit == ParameterUnit::Pan)
  {
    // Pan is a position, not a quantity with a unit, so it always reads L/C/R.
    const double percent = roundForDisplay(value * 100.0, precision);
    if (percent < 0.0)
    {
      return formatInto(buffer, "{:.{}f}L", -percent, precision);
    }
    if (percent > 0.0)
    {
      return formatInto(buffer, "{:.{}f}R", percent, precision);
    }
    return formatInto(buffer, "C");
  }

  if (unit == ParameterUnit::Hertz && label == UnitLabel::Include && value >= 1000.0)
  {
    return formatInto(buffer, "{:.2f} kHz", roundForDisplay(value / 1000.0, 2));
  }

  const double rounded = roundForDisplay(value, precision);
  const std::string_view suffix = getUnitSuffix(unit);
  if (label == UnitLabel::Omit || suffix.empty())
  {
    return formatInto(buffer, "{:.{}f}", rounded, precision);
  }
  return formatInto(buffer, "{:.{}f}{}{}", rounded, precision, getUnitSeparator(unit), suffix);
}

}  // namespace detail

/// Format a parameter value to a display string based on its unit.
/// Precision comes from displayPrecision(), so every format wrapper shows the same readout.
/// @param value The parameter value (plain, not normalized)
/// @param unit The parameter unit
/// @param buffer Output buffer; always null-terminated when non-empty
/// @param label Whether to append the unit label
/// @return Number of characters written, or -1 if the buffer is empty or too small
inline int formatParameterValue(double value, ParameterUnit unit, std::span<char> buffer, UnitLabel label = UnitLabel::Include)
{
  return detail::formatNumber(value, unit, displayPrecision(unit), buffer, label);
}

/// Format a parameter value, using its enumerated value string when it has one.
/// Stepped parameters are shown as whole numbers.
/// @return Number of characters written, or -1 if the buffer is empty or too small
inline int formatParameterValue(const ParameterInfo& info, double value, std::span<char> buffer, UnitLabel label = UnitLabel::Include)
{
  if (const auto valueString = info.getValueString(value); !valueString.empty())
  {
    return detail::formatInto(buffer, "{}", valueString);
  }
  return detail::formatNumber(value, info.unit, displayPrecision(info), buffer, label);
}

/// Format a parameter value as a std::string (allocates; not for the audio thread).
inline std::string formatParameterValue(const ParameterInfo& info, double value, UnitLabel label = UnitLabel::Include)
{
  char buffer[64];
  if (formatParameterValue(info, value, std::span<char>(buffer), label) < 0)
  {
    return std::format("{}", value);
  }
  return std::string(buffer);
}

/// Parse a display string to a parameter value
/// @param text The text to parse
/// @param unit The parameter unit (used for suffix detection)
/// @param value Output value
/// @return true if parsing succeeded
inline bool parseParameterValue(const char* text, ParameterUnit unit, double& value)
{
  if (!text || text[0] == '\0')
  {
    return false;
  }

  // Handle special case for Pan "C" or "c" (center)
  if (unit == ParameterUnit::Pan && (text[0] == 'C' || text[0] == 'c'))
  {
    value = 0.0;
    return true;
  }

  // Parse the numeric part
  char* end = nullptr;
  const double parsed = std::strtod(text, &end);

  if (end == text)
  {
    return false;  // No number found
  }

  // Skip whitespace after number
  while (end && (*end == ' ' || *end == '\t'))
  {
    ++end;
  }

  // Check for unit suffixes
  if (end && *end != '\0')
  {
    // Check for kHz suffix
    if (unit == ParameterUnit::Hertz)
    {
      if (*end == 'k' || *end == 'K')
      {
        value = parsed * 1000.0;
        return true;
      }
    }

    // Check for Pan suffix (L/R)
    if (unit == ParameterUnit::Pan)
    {
      if (*end == 'L' || *end == 'l')
      {
        value = -parsed / 100.0;
        return true;
      }
      else if (*end == 'R' || *end == 'r')
      {
        value = parsed / 100.0;
        return true;
      }
      else if (*end == 'C' || *end == 'c')
      {
        value = 0.0;
        return true;
      }
    }
  }

  value = parsed;
  return true;
}

/// Parse and clamp a parameter value to valid range.
/// Accepts the parameter's enumerated value strings as well as numeric text,
/// so anything formatParameterValue() produces round-trips.
/// @param text The text to parse
/// @param info The parameter info (for unit, range and value strings)
/// @param value Output value
/// @return true if parsing succeeded
inline bool parseAndClampParameterValue(const char* text, const ParameterInfo& info, double& value)
{
  if (text && info.hasValueStrings())
  {
    const std::string_view textView(text);
    for (std::size_t i = 0; i < info.valueStringCount; ++i)
    {
      if (info.valueStrings[i] == textView)
      {
        value = info.minValue + static_cast<double>(i);
        return true;
      }
    }
  }

  if (!parseParameterValue(text, info.unit, value))
  {
    return false;
  }

  // Clamp to valid range
  value = std::clamp(value, info.minValue, info.maxValue);
  return true;
}

}  // namespace mplug
