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

  // Processing (noexcept for RT safety)
  requires noexcept(plugin.process(std::declval<AudioInputsView>(), std::declval<AudioOutputsView>()));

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

} // namespace mplug
