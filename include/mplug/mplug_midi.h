#pragma once

#include "mplug_types.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mplug
{

// A MIDI 1.0 channel voice message as raw bytes (2 or 3 of them)
struct MidiBytes
{
  std::array<uint8_t, 3> data{};
  uint8_t size = 0;
};

// Convert a normalized 0..1 value to a 7-bit MIDI data byte
inline uint8_t toMidiDataByte(float normalized) noexcept { return static_cast<uint8_t>(std::clamp(std::lround(normalized * 127.0f), 0L, 127L)); }

// Convert a normalized -1..1 pitch bend to a 14-bit MIDI value (centre 8192)
inline uint16_t toMidiPitchBend(float normalized) noexcept { return static_cast<uint16_t>(std::clamp(std::lround((normalized + 1.0f) * 8192.0f), 0L, 16383L)); }

// Encode a MidiEvent as raw MIDI 1.0 bytes, for format wrappers whose hosts take
// byte messages. The sample offset is not part of the encoding. Real-time safe.
inline MidiBytes toMidiBytes(const MidiEvent& event) noexcept
{
  const auto status = [](uint8_t message, uint8_t channel) { return static_cast<uint8_t>(message | (channel & 0x0F)); };
  const auto dataByte = [](uint8_t value) { return static_cast<uint8_t>(value & 0x7F); };

  switch (event.type)
  {
  case MidiEvent::Type::NoteOn: {
    // A note-on with velocity 0 means note-off on the wire, so a quiet but
    // audible note must not round down to it.
    auto velocity = toMidiDataByte(event.note.velocity);
    if (velocity == 0 && event.note.velocity > 0.0f)
    {
      velocity = 1;
    }
    return {{status(0x90, event.note.channel), dataByte(event.note.note), velocity}, 3};
  }

  case MidiEvent::Type::NoteOff:
    return {{status(0x80, event.note.channel), dataByte(event.note.note), toMidiDataByte(event.note.velocity)}, 3};

  case MidiEvent::Type::ControlChange:
    return {{status(0xB0, event.control.channel), dataByte(event.control.controller), toMidiDataByte(event.control.value)}, 3};

  case MidiEvent::Type::PitchBend: {
    const auto bend = toMidiPitchBend(event.pitchBend.value);
    return {{status(0xE0, event.pitchBend.channel), static_cast<uint8_t>(bend & 0x7F), static_cast<uint8_t>((bend >> 7) & 0x7F)}, 3};
  }

  case MidiEvent::Type::Aftertouch:
    return {{status(0xA0, event.aftertouch.channel), dataByte(event.aftertouch.note), toMidiDataByte(event.aftertouch.pressure)}, 3};

  case MidiEvent::Type::ChannelPressure:
    return {{status(0xD0, event.channelPressure.channel), toMidiDataByte(event.channelPressure.pressure), 0}, 2};
  }

  return {};
}

// Clamp an event's sample offset into the current block, for hosts that reject
// (or misbehave on) out-of-range event times.
inline uint32_t clampSampleOffset(int32_t sampleOffset, uint32_t frameCount) noexcept
{
  if (sampleOffset <= 0 || frameCount == 0)
  {
    return 0;
  }
  return std::min(static_cast<uint32_t>(sampleOffset), frameCount - 1);
}

} // namespace mplug
