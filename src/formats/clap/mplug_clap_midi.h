#pragma once

#include <mplug/mplug_midi.h>

#include <clap/clap.h>

namespace mplug::clap
{

// Whether generated notes must go to this host as raw MIDI instead of CLAP note
// events: true when the host reports its note dialects and supports MIDI but not
// CLAP notes. A host that does not report dialects gets CLAP note events, the
// note port's preferred dialect. Main thread only.
inline bool hostNeedsNotesAsMidi(const clap_host* host) noexcept
{
  if (host == nullptr || host->get_extension == nullptr)
  {
    return false;
  }

  const auto* notePorts = static_cast<const clap_host_note_ports*>(host->get_extension(host, CLAP_EXT_NOTE_PORTS));
  if (notePorts == nullptr || notePorts->supported_dialects == nullptr)
  {
    return false;
  }

  const auto dialects = notePorts->supported_dialects(host);
  return (dialects & CLAP_NOTE_DIALECT_CLAP) == 0 && (dialects & CLAP_NOTE_DIALECT_MIDI) != 0;
}

// Push a plugin's generated MIDI to the host's output event queue. Shared by the
// native CLAP and WCLAP wrappers. Notes go out as CLAP note events (the note
// port's preferred dialect, keeping full velocity resolution) unless notesAsMidi
// is set for a host that only takes MIDI (see hostNeedsNotesAsMidi); everything
// else goes out as raw MIDI. Events must already be in ascending sample-offset
// order, as CLAP requires of the output queue. Real-time safe.
inline void pushMidiOutput(const clap_output_events* out, MidiEventsView events, uint32_t frameCount, bool notesAsMidi = false, int16_t portIndex = 0) noexcept
{
  if (out == nullptr)
  {
    return;
  }

  for (const auto& event : events)
  {
    const auto time = clampSampleOffset(event.sampleOffset, frameCount);

    if (!notesAsMidi && (event.type == MidiEvent::Type::NoteOn || event.type == MidiEvent::Type::NoteOff))
    {
      clap_event_note note{};
      note.header.size = sizeof(note);
      note.header.time = time;
      note.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
      note.header.type = (event.type == MidiEvent::Type::NoteOn) ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF;
      note.header.flags = 0;
      note.note_id = -1;
      note.port_index = portIndex;
      note.channel = static_cast<int16_t>(event.note.channel & 0x0F);
      note.key = static_cast<int16_t>(event.note.note & 0x7F);
      note.velocity = static_cast<double>(event.note.velocity);
      out->try_push(out, &note.header);
      continue;
    }

    const auto bytes = toMidiBytes(event);
    if (bytes.size == 0)
    {
      continue;
    }

    clap_event_midi midi{};
    midi.header.size = sizeof(midi);
    midi.header.time = time;
    midi.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
    midi.header.type = CLAP_EVENT_MIDI;
    midi.header.flags = 0;
    midi.port_index = static_cast<uint16_t>(portIndex);
    midi.data[0] = bytes.data[0];
    midi.data[1] = bytes.data[1];
    midi.data[2] = bytes.data[2];
    out->try_push(out, &midi.header);
  }
}

} // namespace mplug::clap
