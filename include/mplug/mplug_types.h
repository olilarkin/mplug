#pragma once

#include <choc/audio/choc_SampleBuffers.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace mplug
{

enum class ParameterUnit
{
  Generic,
  Decibels,
  Percent,
  Hertz,
  Milliseconds,
  Seconds,
  Samples,
  Semitones,
  Cents,
  Octaves,
  Pan,
  Ratio
};

enum class ParameterFlags : uint32_t
{
  None = 0,
  Automatable = 1 << 0,
  Stepped = 1 << 1,
  Hidden = 1 << 2,
  Bypass = 1 << 3,
  ReadOnly = 1 << 4
};

constexpr ParameterFlags operator|(ParameterFlags a, ParameterFlags b)
{
  return static_cast<ParameterFlags>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr ParameterFlags operator&(ParameterFlags a, ParameterFlags b)
{
  return static_cast<ParameterFlags>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

constexpr bool hasFlag(ParameterFlags flags, ParameterFlags flag)
{
  return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(flag)) != 0;
}

struct ParameterInfo
{
  std::string_view name;
  std::string_view shortName;
  double minValue;
  double maxValue;
  double defaultValue;
  ParameterFlags flags = ParameterFlags::Automatable;
  ParameterUnit unit = ParameterUnit::Generic;

  // Value strings for enumerated (stepped) parameters
  // Use with makeValueStrings() helper for compile-time initialization
  const std::string_view* valueStrings = nullptr;
  std::size_t valueStringCount = 0;

  constexpr bool isAutomatable() const { return hasFlag(flags, ParameterFlags::Automatable); }
  constexpr bool isStepped() const { return hasFlag(flags, ParameterFlags::Stepped); }
  constexpr bool isHidden() const { return hasFlag(flags, ParameterFlags::Hidden); }
  constexpr bool isBypass() const { return hasFlag(flags, ParameterFlags::Bypass); }
  constexpr bool isReadOnly() const { return hasFlag(flags, ParameterFlags::ReadOnly); }
  constexpr bool hasValueStrings() const { return valueStrings != nullptr && valueStringCount > 0; }

  // Get value string for a given value (returns empty if out of range or no strings)
  constexpr std::string_view getValueString(double value) const
  {
    if (!hasValueStrings())
      return {};
    auto index = static_cast<std::size_t>(value - minValue + 0.5);
    if (index >= valueStringCount)
      return {};
    return valueStrings[index];
  }
};

enum class BusType
{
  Main,
  Aux,
  SideChain
};

enum class BusFlags : uint32_t
{
  None = 0,
  Optional = 1 << 0,
  FlexibleChannels = 1 << 1,  // Supports any channel count (n×n configuration)
};

constexpr BusFlags operator|(BusFlags a, BusFlags b)
{
  return static_cast<BusFlags>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

constexpr BusFlags operator&(BusFlags a, BusFlags b)
{
  return static_cast<BusFlags>(static_cast<uint32_t>(a) & static_cast<uint32_t>(b));
}

struct BusInfo
{
  std::string_view name;
  int channelCount = 0;
  BusType type = BusType::Main;
  BusFlags flags = BusFlags::None;

  constexpr bool isOptional() const { return (flags & BusFlags::Optional) != BusFlags::None; }
  constexpr bool isFlexible() const { return (flags & BusFlags::FlexibleChannels) != BusFlags::None; }
  constexpr bool isMain() const { return type == BusType::Main; }
  constexpr bool isSideChain() const { return type == BusType::SideChain; }
  constexpr bool isAux() const { return type == BusType::Aux; }
};

enum class PluginType
{
  Effect,
  Instrument,
  MidiEffect
};

struct AudioUnitInfo
{
  PluginType type;
  uint32_t subtype;
  uint32_t manufacturer;
  std::string_view identifier;
};

// Audio buffer view type aliases for cleaner process() signatures
using AudioInputsView = choc::buffer::ChannelArrayView<const float>;
using AudioOutputsView = choc::buffer::ChannelArrayView<float>;

// Editor types
struct EditorSize
{
  int width = 0;
  int height = 0;
};

enum class WindowType
{
  Unknown,
  Cocoa,  // macOS NSView*
  UIKit,  // iOS UIView*
  Win32,  // Windows HWND
  X11,    // Linux X11 Window
};

} // namespace mplug
