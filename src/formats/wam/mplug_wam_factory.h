#pragma once

// WAM factory and Emscripten bindings
// Exports C functions that can be called from JavaScript AudioWorkletProcessor

#include "mplug_wam_adapter.h"

#include <emscripten.h>

#include <cstring>
#include <memory>

// WAM plugin registration macro
// Parameters are provided by CMake via preprocessor defines:
//   MPLUG_WAM_ID, MPLUG_WAM_NAME, MPLUG_WAM_VENDOR, MPLUG_WAM_VERSION
#define MPLUG_WAM(PluginClass)                                                                                         \
  static_assert(::mplug::Plugin<PluginClass>, #PluginClass " must satisfy the mplug::Plugin concept");                 \
                                                                                                                       \
  namespace                                                                                                            \
  {                                                                                                                    \
  /* Global adapter instance */                                                                                        \
  static std::unique_ptr<::mplug::wam::WamAdapter<PluginClass>> sAdapter;                                              \
                                                                                                                       \
  /* Temporary buffer for string returns */                                                                            \
  static char sStringBuffer[256];                                                                                      \
  }                                                                                                                    \
                                                                                                                       \
  extern "C"                                                                                                           \
  {                                                                                                                    \
    /* Plugin lifecycle */                                                                                             \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_create()                                                                                                   \
    {                                                                                                                  \
      if (sAdapter)                                                                                                    \
      {                                                                                                                \
        return 0;                                                                                                      \
      }                                                                                                                \
      sAdapter = std::make_unique<::mplug::wam::WamAdapter<PluginClass>>();                                            \
      return 1;                                                                                                        \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    void wam_destroy()                                                                                                 \
    {                                                                                                                  \
      sAdapter.reset();                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    void wam_prepare(double sampleRate, int maxBlockSize)                                                              \
    {                                                                                                                  \
      if (sAdapter)                                                                                                    \
      {                                                                                                                \
        sAdapter->prepare(sampleRate, maxBlockSize);                                                                   \
      }                                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    void wam_reset()                                                                                                   \
    {                                                                                                                  \
      if (sAdapter)                                                                                                    \
      {                                                                                                                \
        sAdapter->reset();                                                                                             \
      }                                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    /* Audio processing */                                                                                             \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    void wam_process(const float* inputBuffer, float* outputBuffer, int frameCount,                                    \
                     int inputChannelCount, int outputChannelCount)                                                    \
    {                                                                                                                  \
      if (sAdapter)                                                                                                    \
      {                                                                                                                \
        sAdapter->process(inputBuffer, outputBuffer, frameCount, inputChannelCount, outputChannelCount);               \
      }                                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    /* Parameter access */                                                                                             \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_get_parameter_count()                                                                                      \
    {                                                                                                                  \
      return static_cast<int>(PluginClass::parameterCount());                                                          \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    double wam_get_parameter_value(int index)                                                                          \
    {                                                                                                                  \
      if (sAdapter && index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                   \
      {                                                                                                                \
        return sAdapter->getParameterValue(static_cast<std::size_t>(index));                                           \
      }                                                                                                                \
      return 0.0;                                                                                                      \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    void wam_set_parameter_value(int index, double value)                                                              \
    {                                                                                                                  \
      if (sAdapter && index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                   \
      {                                                                                                                \
        sAdapter->setParameterValue(static_cast<std::size_t>(index), value);                                           \
      }                                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    /* Parameter metadata */                                                                                           \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    const char* wam_get_parameter_name(int index)                                                                      \
    {                                                                                                                  \
      if (index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                               \
      {                                                                                                                \
        const auto info = PluginClass::parameterInfo(static_cast<std::size_t>(index));                                 \
        const auto len = std::min(info.name.size(), sizeof(sStringBuffer) - 1);                                        \
        std::memcpy(sStringBuffer, info.name.data(), len);                                                             \
        sStringBuffer[len] = '\0';                                                                                     \
        return sStringBuffer;                                                                                          \
      }                                                                                                                \
      return "";                                                                                                       \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    double wam_get_parameter_min(int index)                                                                            \
    {                                                                                                                  \
      if (index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                               \
      {                                                                                                                \
        return PluginClass::parameterInfo(static_cast<std::size_t>(index)).minValue;                                   \
      }                                                                                                                \
      return 0.0;                                                                                                      \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    double wam_get_parameter_max(int index)                                                                            \
    {                                                                                                                  \
      if (index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                               \
      {                                                                                                                \
        return PluginClass::parameterInfo(static_cast<std::size_t>(index)).maxValue;                                   \
      }                                                                                                                \
      return 1.0;                                                                                                      \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    double wam_get_parameter_default(int index)                                                                        \
    {                                                                                                                  \
      if (index >= 0 && static_cast<std::size_t>(index) < PluginClass::parameterCount())                               \
      {                                                                                                                \
        return PluginClass::parameterInfo(static_cast<std::size_t>(index)).defaultValue;                               \
      }                                                                                                                \
      return 0.0;                                                                                                      \
    }                                                                                                                  \
                                                                                                                       \
    /* Plugin metadata */                                                                                              \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    const char* wam_get_plugin_name()                                                                                  \
    {                                                                                                                  \
      return MPLUG_WAM_NAME;                                                                                           \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    const char* wam_get_plugin_id()                                                                                    \
    {                                                                                                                  \
      return MPLUG_WAM_ID;                                                                                             \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    const char* wam_get_vendor()                                                                                       \
    {                                                                                                                  \
      return MPLUG_WAM_VENDOR;                                                                                         \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    const char* wam_get_version()                                                                                      \
    {                                                                                                                  \
      return MPLUG_WAM_VERSION;                                                                                        \
    }                                                                                                                  \
                                                                                                                       \
    /* I/O configuration */                                                                                            \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_get_input_channel_count()                                                                                  \
    {                                                                                                                  \
      return ::mplug::totalInputChannels<PluginClass>();                                                               \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_get_output_channel_count()                                                                                 \
    {                                                                                                                  \
      return ::mplug::totalOutputChannels<PluginClass>();                                                              \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_is_instrument()                                                                                            \
    {                                                                                                                  \
      if constexpr (::mplug::processesMidi<PluginClass>())                                                             \
      {                                                                                                                \
        return (PluginClass::inputBusCount() == 0 ||                                                                   \
                (PluginClass::inputBusCount() > 0 && PluginClass::inputBusInfo(0).isOptional()))                       \
                 ? 1                                                                                                   \
                 : 0;                                                                                                  \
      }                                                                                                                \
      return 0;                                                                                                        \
    }                                                                                                                  \
                                                                                                                       \
    EMSCRIPTEN_KEEPALIVE                                                                                               \
    int wam_processes_midi()                                                                                           \
    {                                                                                                                  \
      return ::mplug::processesMidi<PluginClass>() ? 1 : 0;                                                            \
    }                                                                                                                  \
  }                                                                                                                    \
                                                                                                                       \
  namespace mplug::wam::detail                                                                                         \
  {                                                                                                                    \
  inline void mplugWamRegistered##PluginClass() {}                                                                     \
  }
