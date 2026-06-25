#pragma once

#include "mplug_types.h"

#include <concepts>
#include <cstddef>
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

} // namespace mplug
