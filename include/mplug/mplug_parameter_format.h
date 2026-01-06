#pragma once

#include "mplug_types.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace mplug
{

/// Format a parameter value to a display string based on its unit
/// @param value The parameter value
/// @param unit The parameter unit
/// @param buffer Output buffer for the string
/// @param bufferSize Size of the output buffer
/// @return Number of characters written, or -1 on error
inline int formatParameterValue(double value, ParameterUnit unit, char* buffer, std::size_t bufferSize)
{
  if (!buffer || bufferSize == 0)
  {
    return -1;
  }

  int written = 0;

  switch (unit)
  {
    case ParameterUnit::Decibels:
      written = std::snprintf(buffer, bufferSize, "%.2f dB", value);
      break;

    case ParameterUnit::Percent:
      written = std::snprintf(buffer, bufferSize, "%.1f%%", value);
      break;

    case ParameterUnit::Hertz:
      if (value >= 1000.0)
      {
        written = std::snprintf(buffer, bufferSize, "%.2f kHz", value / 1000.0);
      }
      else
      {
        written = std::snprintf(buffer, bufferSize, "%.1f Hz", value);
      }
      break;

    case ParameterUnit::Milliseconds:
      written = std::snprintf(buffer, bufferSize, "%.1f ms", value);
      break;

    case ParameterUnit::Seconds:
      written = std::snprintf(buffer, bufferSize, "%.2f s", value);
      break;

    case ParameterUnit::Samples:
      written = std::snprintf(buffer, bufferSize, "%.0f smp", value);
      break;

    case ParameterUnit::Semitones:
      written = std::snprintf(buffer, bufferSize, "%.1f st", value);
      break;

    case ParameterUnit::Cents:
      written = std::snprintf(buffer, bufferSize, "%.0f ct", value);
      break;

    case ParameterUnit::Octaves:
      written = std::snprintf(buffer, bufferSize, "%.2f oct", value);
      break;

    case ParameterUnit::Pan:
      if (value < -0.01)
      {
        written = std::snprintf(buffer, bufferSize, "%.0fL", -value * 100.0);
      }
      else if (value > 0.01)
      {
        written = std::snprintf(buffer, bufferSize, "%.0fR", value * 100.0);
      }
      else
      {
        written = std::snprintf(buffer, bufferSize, "C");
      }
      break;

    case ParameterUnit::Ratio:
      written = std::snprintf(buffer, bufferSize, "%.1f:1", value);
      break;

    case ParameterUnit::Generic:
    default:
      written = std::snprintf(buffer, bufferSize, "%.2f", value);
      break;
  }

  return (written > 0 && static_cast<std::size_t>(written) < bufferSize) ? written : -1;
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

/// Parse and clamp a parameter value to valid range
/// @param text The text to parse
/// @param info The parameter info (for unit and range)
/// @param value Output value
/// @return true if parsing succeeded
inline bool parseAndClampParameterValue(const char* text, const ParameterInfo& info, double& value)
{
  if (!parseParameterValue(text, info.unit, value))
  {
    return false;
  }

  // Clamp to valid range
  value = std::clamp(value, info.minValue, info.maxValue);
  return true;
}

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

}  // namespace mplug
