#pragma once

#include "mplug_types.h"

#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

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

// Tail length: how long a plugin keeps producing sound after its input goes
// silent (reverb/delay decay). Hosts use it to keep processing, and to extend
// offline renders, until the tail has rung out.
//
// A plugin opts in by declaring
//   double tailSeconds() const noexcept;
// It may be a static constexpr function for a fixed tail, or a member that
// follows a parameter such as decay time. It can be called on the audio thread,
// so it must be noexcept and real-time safe. Return kInfiniteTail for a plugin
// whose output never decays to silence.
inline constexpr double kInfiniteTail = std::numeric_limits<double>::infinity();

// Sample-count form of an infinite tail (the value VST3 and CLAP use for it)
inline constexpr uint32_t kInfiniteTailSamples = std::numeric_limits<uint32_t>::max();

// Helper to check if a plugin declares a tail length
template<Plugin T>
constexpr bool hasTail()
{
  if constexpr (requires(const T& plugin) { { plugin.tailSeconds() } -> std::convertible_to<double>; })
  {
    static_assert(noexcept(std::declval<const T&>().tailSeconds()), "tailSeconds() can run on the audio thread and must be noexcept");
    return true;
  }
  return false;
}

// Helper to get a plugin's tail length in seconds (0 if not declared).
// Negative and NaN values are treated as no tail.
template<Plugin T>
constexpr double tailSeconds(const T& plugin) noexcept
{
  if constexpr (hasTail<T>())
  {
    const double seconds = plugin.tailSeconds();
    return seconds > 0.0 ? seconds : 0.0;
  }
  return 0.0;
}

// Helper to get a plugin's tail length in samples at the given sample rate,
// rounded up. Returns kInfiniteTailSamples for an infinite (or unrepresentably
// long) tail.
template<Plugin T>
inline uint32_t tailSamples(const T& plugin, double sampleRate) noexcept
{
  const double samples = tailSeconds(plugin) * sampleRate;
  if (!(samples > 0.0))
  {
    return 0;
  }
  if (samples >= static_cast<double>(kInfiniteTailSamples))
  {
    return kInfiniteTailSamples;
  }
  return static_cast<uint32_t>(std::ceil(samples));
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
