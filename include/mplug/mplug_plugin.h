#pragma once

#include "mplug_types.h"

#include <cmath>
#include <concepts>
#include <cstddef>
#include <string_view>
#include <utility>

namespace mplug
{

template<typename T>
concept Plugin = requires(T& plugin, const T& constPlugin)
{
  // Static metadata (constexpr)
  { T::name() } -> std::convertible_to<std::string_view>;
  { T::inputBusCount() } -> std::convertible_to<std::size_t>;
  { T::outputBusCount() } -> std::convertible_to<std::size_t>;
  { T::inputBusInfo(std::size_t{}) } -> std::convertible_to<BusInfo>;
  { T::outputBusInfo(std::size_t{}) } -> std::convertible_to<BusInfo>;
  { T::parameterCount() } -> std::convertible_to<std::size_t>;
  { T::parameterInfo(std::size_t{}) } -> std::same_as<ParameterInfo>;

  // Lifecycle
  { plugin.prepare(double{}, int{}) } -> std::same_as<void>;
  { plugin.reset() } -> std::same_as<void>;

  // Processing (noexcept for RT safety) — matches plugin's SampleType
  requires noexcept(plugin.process(std::declval<AudioInputs<SampleTypeOf<T>>>(), std::declval<AudioOutputs<SampleTypeOf<T>>>()));

  // Parameter access
  { constPlugin.getParameterValue(std::size_t{}) } -> std::convertible_to<double>;
  { plugin.setParameterValue(std::size_t{}, double{}) } -> std::same_as<void>;
};

template<Plugin T>
constexpr int totalInputChannels()
{
  int total = 0;
  for (std::size_t i = 0; i < T::inputBusCount(); ++i)
    total += T::inputBusInfo(i).channelCount;
  return total;
}

template<Plugin T>
constexpr int totalOutputChannels()
{
  int total = 0;
  for (std::size_t i = 0; i < T::outputBusCount(); ++i)
    total += T::outputBusInfo(i).channelCount;
  return total;
}

// Concept to detect if a plugin processes MIDI
template<typename T>
concept MidiCapablePlugin = Plugin<T> && requires {
  { T::processesMidi() } -> std::convertible_to<bool>;
} && T::processesMidi();

// Helper to check MIDI capability at compile time
template<Plugin T>
constexpr bool processesMidi()
{
  if constexpr (requires { { T::processesMidi() } -> std::convertible_to<bool>; })
  {
    return T::processesMidi();
  }
  return false;
}

// Helper to check if a plugin generates MIDI output
template<Plugin T>
constexpr bool generatesMidi()
{
  if constexpr (requires { { T::generatesMidi() } -> std::convertible_to<bool>; })
  {
    return T::generatesMidi();
  }
  return false;
}

// Helper to check if a plugin has a process() overload that accepts MIDI events
// This is used for polyphonic instruments that need MIDI note on/off events
template<Plugin T>
constexpr bool hasMidiProcess()
{
  if constexpr (requires(T& p) {
                  {
                    p.process(std::declval<AudioInputs<SampleTypeOf<T>>>(), std::declval<AudioOutputs<SampleTypeOf<T>>>(),
                              std::declval<MidiEventsView>())
                  } noexcept;
                })
  {
    return true;
  }
  return false;
}

// Helper to check if a plugin wants host transport info (tempo, play state, song
// position). Plugins opt in by declaring
//   void setTransport(const TransportInfo& transport) noexcept;
// Format wrappers call it on the audio thread immediately before each process().
template<Plugin T>
constexpr bool receivesTransport()
{
  if constexpr (requires(T& plugin, const TransportInfo& transport) { plugin.setTransport(transport); })
  {
    static_assert(noexcept(std::declval<T&>().setTransport(std::declval<const TransportInfo&>())),
                  "setTransport() runs on the audio thread and must be noexcept");
    return true;
  }
  return false;
}

// Helper to check if a plugin has flexible channel support
template<Plugin T>
constexpr bool hasFlexibleChannels()
{
  for (std::size_t i = 0; i < T::inputBusCount(); ++i)
  {
    if (T::inputBusInfo(i).isFlexible())
    {
      return true;
    }
  }
  for (std::size_t i = 0; i < T::outputBusCount(); ++i)
  {
    if (T::outputBusInfo(i).isFlexible())
    {
      return true;
    }
  }
  return false;
}

// Helper to check if a plugin has an editor
template<Plugin T>
constexpr bool hasEditor()
{
  if constexpr (requires { { T::hasEditor() } -> std::convertible_to<bool>; })
  {
    return T::hasEditor();
  }
  return false;
}

// Helper to get default editor size
template<Plugin T>
constexpr EditorSize defaultEditorSize()
{
  if constexpr (requires { { T::defaultEditorSize() } -> std::same_as<EditorSize>; })
  {
    return T::defaultEditorSize();
  }
  return {0, 0};
}

// Logical <-> physical pixel conversion for high-DPI displays.
//
// A plugin declares its editor sizes (default/min/max) in *logical* pixels. On
// Windows the plugin-GUI window APIs (VST3 IPlugView rect, CLAP win32 get/set_size)
// speak *physical* pixels, and the host reports the display scale factor via
// IPlugViewContentScaleSupport::setContentScaleFactor / clap gui set_scale. These
// convert between the two spaces so the reported size and the native child window
// come up at the right physical size on scaled displays. macOS/Linux window APIs
// use logical pixels and handle HiDPI themselves, so hosts leave the scale at 1.0
// there and these are inert.
inline int toPhysicalPixels(int logical, double scale)
{
  return static_cast<int>(std::lround(logical * scale));
}

inline int toLogicalPixels(int physical, double scale)
{
  return scale > 0.0 ? static_cast<int>(std::lround(physical / scale)) : physical;
}

// Helper to get plugin latency in samples (0 if not declared)
template<Plugin T>
constexpr uint32_t latency()
{
  if constexpr (requires { { T::latency() } -> std::convertible_to<uint32_t>; })
  {
    return T::latency();
  }
  return 0;
}

// Helper to check if editor is resizable
template<Plugin T>
constexpr bool editorResizable()
{
  if constexpr (requires { { T::editorResizable() } -> std::convertible_to<bool>; })
  {
    return T::editorResizable();
  }
  return false;
}

// Minimum / maximum editor size (in logical pixels). A zero on either axis means
// "unconstrained" on that axis. Plugins opt in by declaring a static
// editorMinSize()/editorMaxSize() returning EditorSize.
template<Plugin T>
constexpr EditorSize editorMinSize()
{
  if constexpr (requires { { T::editorMinSize() } -> std::same_as<EditorSize>; })
  {
    return T::editorMinSize();
  }
  return {0, 0};
}

template<Plugin T>
constexpr EditorSize editorMaxSize()
{
  if constexpr (requires { { T::editorMaxSize() } -> std::same_as<EditorSize>; })
  {
    return T::editorMaxSize();
  }
  return {0, 0};
}

// When true, the editor's aspect ratio is locked to defaultEditorSize()'s ratio
// during resize. Plugins opt in by declaring static editorPreserveAspectRatio().
template<Plugin T>
constexpr bool editorPreserveAspectRatio()
{
  if constexpr (requires { { T::editorPreserveAspectRatio() } -> std::convertible_to<bool>; })
  {
    return T::editorPreserveAspectRatio();
  }
  return false;
}

// Apply a plugin's editor size constraints to a host-proposed (w, h), in place.
//
// A plugin that needs full control can define a constrainEditorSize(int&, int&)
// member; it wins outright. Otherwise we (optionally) snap to defaultEditorSize()'s
// aspect ratio, then clamp to the declared min/max. Every format wrapper that
// negotiates editor size with the host routes through this so the constraint
// policy lives in one place.
template<Plugin T>
inline void applyEditorSizeConstraints(T& plugin, int& w, int& h)
{
  if constexpr (requires(T& p, int& a, int& b) { p.constrainEditorSize(a, b); })
  {
    plugin.constrainEditorSize(w, h);
    return;
  }

  if constexpr (editorPreserveAspectRatio<T>())
  {
    constexpr auto def = defaultEditorSize<T>();
    if constexpr (def.width > 0 && def.height > 0)
    {
      // Derive height from width so the locked ratio is preserved.
      h = (w * def.height) / def.width;
    }
  }

  constexpr auto mn = editorMinSize<T>();
  constexpr auto mx = editorMaxSize<T>();
  if (mn.width > 0 && w < mn.width)
    w = mn.width;
  if (mn.height > 0 && h < mn.height)
    h = mn.height;
  if (mx.width > 0 && w > mx.width)
    w = mx.width;
  if (mx.height > 0 && h > mx.height)
    h = mx.height;
}

} // namespace mplug
