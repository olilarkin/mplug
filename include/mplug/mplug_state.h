#pragma once

#include "mplug_plugin.h"

#include <choc/containers/choc_Value.h>

#include <cstdint>
#include <vector>

namespace mplug
{

// Detection: plugin provides raw saveState/loadState for full control
template<typename T>
constexpr bool hasRawState()
{
  if constexpr (requires(const T& p) { { p.saveState() } -> std::same_as<std::vector<uint8_t>>; })
  {
    if constexpr (requires(T& p) { { p.loadState(static_cast<const uint8_t*>(nullptr), std::size_t{}) } -> std::same_as<bool>; })
    {
      return true;
    }
  }
  return false;
}

// Detection: plugin provides optional custom state alongside auto-serialized parameters
template<typename T>
constexpr bool hasCustomState()
{
  if constexpr (requires(const T& p) { { p.saveCustomState() } -> std::same_as<choc::value::Value>; })
  {
    if constexpr (requires(T& p, const choc::value::ValueView& v) { { p.loadCustomState(v) } -> std::same_as<void>; })
    {
      return true;
    }
  }
  return false;
}

// Serialize plugin state to a byte vector.
// Layer 1: if plugin has raw saveState/loadState, use those directly.
// Layer 2: auto-serialize parameters (+ optional custom data) via CHOC Value binary format.
template<Plugin T>
std::vector<uint8_t> serializeState(const T& plugin)
{
  if constexpr (hasRawState<T>())
  {
    return plugin.saveState();
  }
  else
  {
    auto state = choc::value::createObject("");

    // Auto-serialize parameter values as a float64 vector
    const auto paramCount = static_cast<uint32_t>(T::parameterCount());
    auto params = choc::value::createVector(paramCount, [&](uint32_t i) {
      return plugin.getParameterValue(static_cast<std::size_t>(i));
    });
    state.addMember("params", params);

    // Include custom data if plugin provides it
    if constexpr (hasCustomState<T>())
    {
      state.addMember("custom", plugin.saveCustomState());
    }

    auto serialised = state.serialise();
    return std::move(serialised.data);
  }
}

// Deserialize plugin state from a byte buffer.
// Returns true on success, false if data is corrupted/invalid.
template<Plugin T>
bool deserializeState(T& plugin, const uint8_t* data, std::size_t size)
{
  if (data == nullptr || size == 0)
  {
    return false;
  }

  if constexpr (hasRawState<T>())
  {
    return plugin.loadState(data, size);
  }
  else
  {
#if __cpp_exceptions
    try
    {
#endif
      choc::value::InputData input{data, data + size};
      auto state = choc::value::Value::deserialise(input);

      // Restore parameter values
      if (state.hasObjectMember("params"))
      {
        auto paramsView = state["params"];
        const auto storedCount = paramsView.size();
        const auto actualCount = std::min(static_cast<std::size_t>(storedCount), T::parameterCount());

        for (std::size_t i = 0; i < actualCount; ++i)
        {
          plugin.setParameterValue(i, paramsView[static_cast<uint32_t>(i)].get<double>());
        }
      }

      // Restore custom data if plugin supports it
      if constexpr (hasCustomState<T>())
      {
        if (state.hasObjectMember("custom"))
        {
          plugin.loadCustomState(state["custom"]);
        }
      }

      return true;
#if __cpp_exceptions
    }
    catch (...)
    {
      return false;
    }
#endif
  }
}

} // namespace mplug
