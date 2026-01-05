#pragma once

#include "mplug_types.h"

#include <choc/audio/choc_SampleBuffers.h>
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
  { T::inputChannelCount() } -> std::convertible_to<int>;
  { T::outputChannelCount() } -> std::convertible_to<int>;
  { T::parameterCount() } -> std::convertible_to<std::size_t>;
  { T::parameterInfo(std::size_t{}) } -> std::same_as<ParameterInfo>;

  // Lifecycle
  { plugin.prepare(double{}, int{}) } -> std::same_as<void>;
  { plugin.reset() } -> std::same_as<void>;

  // Processing (noexcept for RT safety)
  requires noexcept(plugin.process(
    std::declval<choc::buffer::ChannelArrayView<const float>>(),
    std::declval<choc::buffer::ChannelArrayView<float>>()));

  // Parameter access
  { constPlugin.getParameterValue(std::size_t{}) } -> std::convertible_to<double>;
  { plugin.setParameterValue(std::size_t{}, double{}) } -> std::same_as<void>;
};

} // namespace mplug
