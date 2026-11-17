#pragma once

#include <mplug/mplug_types.h>

#include <clap/clap.h>

namespace mplug::clap
{

// Convert a CLAP transport event (clap_process::transport, may be null when the
// host has no timeline) to mplug's format-neutral TransportInfo. Shared by the
// native CLAP and WCLAP wrappers. Real-time safe.
inline TransportInfo makeTransportInfo(const clap_event_transport* transport, double sampleRate) noexcept
{
  TransportInfo info;

  if (transport == nullptr)
  {
    return info;
  }

  const auto flags = transport->flags;
  const auto beats = [](clap_beattime time) { return static_cast<double>(time) / static_cast<double>(CLAP_BEATTIME_FACTOR); };

  info.isPlaying = (flags & CLAP_TRANSPORT_IS_PLAYING) != 0;
  info.isRecording = (flags & CLAP_TRANSPORT_IS_RECORDING) != 0;
  info.isLooping = (flags & CLAP_TRANSPORT_IS_LOOP_ACTIVE) != 0;

  if (flags & CLAP_TRANSPORT_HAS_TEMPO)
  {
    info.tempo = transport->tempo;
  }

  if (flags & CLAP_TRANSPORT_HAS_TIME_SIGNATURE)
  {
    info.timeSignature = TimeSignature{static_cast<int>(transport->tsig_num), static_cast<int>(transport->tsig_denom)};
  }

  if (flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE)
  {
    info.positionBeats = beats(transport->song_pos_beats);
    info.barStartBeats = beats(transport->bar_start);
    info.loopStartBeats = beats(transport->loop_start_beats);
    info.loopEndBeats = beats(transport->loop_end_beats);
  }

  if (flags & CLAP_TRANSPORT_HAS_SECONDS_TIMELINE)
  {
    const auto seconds = static_cast<double>(transport->song_pos_seconds) / static_cast<double>(CLAP_SECTIME_FACTOR);
    info.positionSeconds = seconds;

    // CLAP has no sample-based song position; derive it from the seconds timeline.
    if (sampleRate > 0.0)
    {
      info.positionSamples = static_cast<int64_t>(seconds * sampleRate + (seconds < 0.0 ? -0.5 : 0.5));
    }
  }

  return info;
}

} // namespace mplug::clap
