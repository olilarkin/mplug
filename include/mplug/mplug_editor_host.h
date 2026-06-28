#pragma once

#include <cstddef>

namespace mplug
{

// A single host -> UI parameter update, carrying a PLAIN (un-normalized) value
// in the same units the plugin's getParameterValue/setParameterValue use.
struct ParameterChange
{
  std::size_t index;
  double value;
};

// Capacity of the lock-free parameter-sync queues used by format wrappers (the
// host->UI change queue, and CLAP's UI->host outgoing-event queue). Sized to
// comfortably absorb a burst of parameter changes between UI-thread drains.
inline constexpr std::size_t kEditorParameterQueueCapacity = 256;

// Upward channel from a plugin's editor back to the format wrapper / host.
//
// The plugin is headless by default and owns its parameter state; this is the
// only abstraction through which an editor can (a) inform the host of user
// gestures so automation records, and (b) learn about host-originated parameter
// changes (automation playback, preset recall) so the UI stays in sync.
//
// A wrapper that supports editors hands an EditorHost to the plugin via the
// optional plugin.setEditorHost(EditorHost*) hook, called immediately before
// createEditor(). Wrappers that don't implement it simply never call it, and an
// editor must null-check the host and fall back to setParameterValue() (audio
// updates, no automation). All methods are called on the UI / message thread.
class EditorHost
{
public:
  virtual ~EditorHost() = default;

  // --- UI -> host ------------------------------------------------------------
  // Bracket a user interaction so the host can record clean automation. Every
  // performParameterEdit must occur between a begin/end pair for the same index.
  virtual void beginParameterGesture(std::size_t index) = 0;

  // Apply a UI-originated change: updates the plugin value (so DSP follows
  // immediately) AND informs the host (so its parameter view + automation track
  // the edit). Takes a PLAIN value.
  virtual void performParameterEdit(std::size_t index, double plainValue) = 0;

  virtual void endParameterGesture(std::size_t index) = 0;

  // --- host -> UI ------------------------------------------------------------
  // Drain the next host-originated parameter change (automation, generic UI).
  // Returns false when the queue is empty. Call repeatedly from a UI-thread
  // timer. Lock-free; the producer is the audio thread.
  virtual bool popParameterChange(ParameterChange& out) = 0;

  // Returns true exactly once after a bulk state change (preset / setState),
  // signalling the editor to re-read and push every parameter value.
  virtual bool consumeFullRefresh() = 0;
};

} // namespace mplug
