#pragma once

#include <choc/audio/choc_SampleBuffers.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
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

// Number of decimal places to use when displaying a value with this unit.
// Shared across all format wrappers so parameter readouts are consistent.
constexpr int displayPrecision(ParameterUnit unit)
{
  switch (unit)
  {
    case ParameterUnit::Decibels:
    case ParameterUnit::Percent:
    case ParameterUnit::Hertz:
    case ParameterUnit::Milliseconds:
    case ParameterUnit::Semitones:
    case ParameterUnit::Ratio:
      return 1;
    case ParameterUnit::Samples:
    case ParameterUnit::Cents:
    case ParameterUnit::Pan:
      return 0;
    default:
      return 2;
  }
}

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
    // Range-check before converting: casting an out-of-range double to an integer is undefined.
    const double position = value - minValue + 0.5;
    if (!(position >= 0.0 && position < static_cast<double>(valueStringCount)))
      return {};
    return valueStrings[static_cast<std::size_t>(position)];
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

// Detect plugin's SampleType, defaulting to float
template<typename T>
consteval auto sampleTypeOf()
{
  if constexpr (requires { typename T::SampleType; })
    return typename T::SampleType{};
  else
    return float{};
}

template<typename T>
using SampleTypeOf = decltype(sampleTypeOf<T>());

// Templated audio buffer aliases
template<typename T = float>
using AudioInputs = choc::buffer::ChannelArrayView<const T>;

template<typename T = float>
using AudioOutputs = choc::buffer::ChannelArrayView<T>;

// Legacy aliases (equivalent to AudioInputs<float> / AudioOutputs<float>)
using AudioInputsView = AudioInputs<float>;
using AudioOutputsView = AudioOutputs<float>;

// MIDI event types for plugin processing
struct MidiEvent
{
  enum class Type : uint8_t
  {
    NoteOn,
    NoteOff,
    ControlChange,
    PitchBend,
    Aftertouch,
    ChannelPressure
  };

  Type type;
  int32_t sampleOffset;  // Sample offset within the audio block

  union
  {
    struct
    {
      uint8_t channel;   // 0-15
      uint8_t note;      // 0-127
      float velocity;    // 0.0-1.0 (normalized)
    } note;

    struct
    {
      uint8_t channel;
      uint8_t controller;  // 0-127
      float value;         // 0.0-1.0 (normalized)
    } control;

    struct
    {
      uint8_t channel;
      float value;  // -1.0 to 1.0 (normalized, center = 0)
    } pitchBend;

    struct
    {
      uint8_t channel;
      uint8_t note;
      float pressure;  // 0.0-1.0 (normalized)
    } aftertouch;

    struct
    {
      uint8_t channel;
      float pressure;  // 0.0-1.0 (normalized)
    } channelPressure;
  };

  // Decode a raw MIDI 1.0 channel voice message, for format wrappers whose hosts
  // deliver MIDI as bytes. Returns nothing for messages MidiEvent does not
  // represent (program change, system messages). A note-on with velocity 0
  // decodes as a note-off, as the MIDI specification defines it.
  static std::optional<MidiEvent> fromBytes(uint8_t status, uint8_t data1, uint8_t data2, int32_t offset = 0)
  {
    const auto channel = static_cast<uint8_t>(status & 0x0F);
    const auto first = static_cast<uint8_t>(data1 & 0x7F);
    const auto second = static_cast<uint8_t>(data2 & 0x7F);

    MidiEvent e;
    e.sampleOffset = offset;

    switch (status & 0xF0)
    {
      case 0x90:
        e.type = second > 0 ? Type::NoteOn : Type::NoteOff;
        e.note.channel = channel;
        e.note.note = first;
        e.note.velocity = static_cast<float>(second) / 127.0f;
        return e;

      case 0x80:
        e.type = Type::NoteOff;
        e.note.channel = channel;
        e.note.note = first;
        e.note.velocity = static_cast<float>(second) / 127.0f;
        return e;

      case 0xA0:
        e.type = Type::Aftertouch;
        e.aftertouch.channel = channel;
        e.aftertouch.note = first;
        e.aftertouch.pressure = static_cast<float>(second) / 127.0f;
        return e;

      case 0xB0:
        e.type = Type::ControlChange;
        e.control.channel = channel;
        e.control.controller = first;
        e.control.value = static_cast<float>(second) / 127.0f;
        return e;

      case 0xD0:
        e.type = Type::ChannelPressure;
        e.channelPressure.channel = channel;
        e.channelPressure.pressure = static_cast<float>(first) / 127.0f;
        return e;

      case 0xE0:
        e.type = Type::PitchBend;
        e.pitchBend.channel = channel;
        e.pitchBend.value = static_cast<float>(((second << 7) | first) - 8192) / 8192.0f;
        return e;

      default:
        return std::nullopt;
    }
  }

  // Factory methods for creating events
  static MidiEvent noteOn(uint8_t channel, uint8_t noteNum, float vel, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::NoteOn;
    e.sampleOffset = offset;
    e.note.channel = channel;
    e.note.note = noteNum;
    e.note.velocity = vel;
    return e;
  }

  static MidiEvent noteOff(uint8_t channel, uint8_t noteNum, float vel = 0.0f, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::NoteOff;
    e.sampleOffset = offset;
    e.note.channel = channel;
    e.note.note = noteNum;
    e.note.velocity = vel;
    return e;
  }

  static MidiEvent controlChange(uint8_t channel, uint8_t cc, float val, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::ControlChange;
    e.sampleOffset = offset;
    e.control.channel = channel;
    e.control.controller = cc;
    e.control.value = val;
    return e;
  }

  static MidiEvent pitchBendEvent(uint8_t channel, float val, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::PitchBend;
    e.sampleOffset = offset;
    e.pitchBend.channel = channel;
    e.pitchBend.value = val;
    return e;
  }

  static MidiEvent aftertouchEvent(uint8_t channel, uint8_t noteNum, float pressure, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::Aftertouch;
    e.sampleOffset = offset;
    e.aftertouch.channel = channel;
    e.aftertouch.note = noteNum;
    e.aftertouch.pressure = pressure;
    return e;
  }

  static MidiEvent channelPressureEvent(uint8_t channel, float pressure, int32_t offset = 0)
  {
    MidiEvent e;
    e.type = Type::ChannelPressure;
    e.sampleOffset = offset;
    e.channelPressure.channel = channel;
    e.channelPressure.pressure = pressure;
    return e;
  }
};

// MIDI event view for passing to process()
using MidiEventsView = std::span<const MidiEvent>;

// Musical time signature, e.g. 3/4 or 6/8
struct TimeSignature
{
  int numerator = 4;
  int denominator = 4;

  constexpr bool operator==(const TimeSignature&) const = default;

  // Length of one bar in quarter notes (4/4 = 4.0, 6/8 = 3.0)
  constexpr double quarterNotesPerBar() const { return denominator > 0 ? numerator * 4.0 / denominator : 0.0; }
};

// Host transport state at the first sample of the current audio block.
//
// Hosts differ in what they report, so everything beyond the play/record/loop
// flags is optional: an empty field means "the host did not provide this", and
// the plugin should fall back to its own default. All musical positions are in
// quarter notes, whatever the time signature.
//
// A plugin opts in by declaring
//   void setTransport(const mplug::TransportInfo& transport) noexcept;
// which the format wrapper calls on the audio thread immediately before each
// process() call. Wrappers with no host timeline (standalone app, CLI, Python,
// Max) never call it.
struct TransportInfo
{
  bool isPlaying = false;
  bool isRecording = false;
  bool isLooping = false;

  std::optional<double> tempo;                   // Beats (quarter notes) per minute
  std::optional<TimeSignature> timeSignature;

  std::optional<double> positionBeats;           // Song position in quarter notes
  std::optional<double> barStartBeats;           // Position of the start of the current bar, in quarter notes
  std::optional<double> positionSeconds;         // Song position in seconds
  std::optional<int64_t> positionSamples;        // Song position in samples

  std::optional<double> loopStartBeats;          // Loop/cycle range in quarter notes
  std::optional<double> loopEndBeats;

  // Duration of one quarter note in samples at the given sample rate, or
  // nothing if the host reported no (or a nonsensical) tempo.
  constexpr std::optional<double> samplesPerBeat(double sampleRate) const
  {
    if (!tempo || *tempo <= 0.0)
      return std::nullopt;
    return sampleRate * 60.0 / *tempo;
  }
};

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
