#pragma once

// WCLAP factory and entry point macro
// Minimal implementation without clap-helpers dependency

#include "mplug_wclap_adapter.h"

#include <clap/clap.h>

#include <cstring>

namespace mplug::wclap
{

// Helper to determine CLAP plugin features from mplug plugin traits
template<Plugin PluginType>
struct PluginFeatures
{
  static constexpr bool isInstrument()
  {
    if constexpr (processesMidi<PluginType>())
    {
      return PluginType::inputBusCount() == 0 ||
             (PluginType::inputBusCount() > 0 && PluginType::inputBusInfo(0).isOptional());
    }
    return false;
  }

  static constexpr bool isNoteEffect()
  {
    if constexpr (requires { { PluginType::generatesMidi() } -> std::convertible_to<bool>; })
    {
      return processesMidi<PluginType>() && PluginType::generatesMidi();
    }
    return false;
  }

  static constexpr bool isAudioEffect()
  {
    return PluginType::inputBusCount() > 0 && PluginType::outputBusCount() > 0 && !isInstrument();
  }
};

}  // namespace mplug::wclap

// WCLAP plugin registration macro
// Parameters are provided by CMake via preprocessor defines:
//   MPLUG_WCLAP_ID, MPLUG_WCLAP_NAME, MPLUG_WCLAP_VENDOR, MPLUG_WCLAP_URL,
//   MPLUG_WCLAP_VERSION, MPLUG_WCLAP_DESCRIPTION, MPLUG_WCLAP_FEATURES
#define MPLUG_WCLAP(PluginClass)                                                                                       \
  static_assert(::mplug::Plugin<PluginClass>, #PluginClass " must satisfy the mplug::Plugin concept");                 \
                                                                                                                       \
  namespace                                                                                                            \
  {                                                                                                                    \
  /* Feature strings - populated by CMake defines */                                                                   \
  static const char* sFeatures[] = {MPLUG_WCLAP_FEATURES nullptr};                                                     \
                                                                                                                       \
  /* Plugin descriptor */                                                                                              \
  static const clap_plugin_descriptor_t sDescriptor = {                                                                \
    .clap_version = CLAP_VERSION,                                                                                      \
    .id = MPLUG_WCLAP_ID,                                                                                              \
    .name = MPLUG_WCLAP_NAME,                                                                                          \
    .vendor = MPLUG_WCLAP_VENDOR,                                                                                      \
    .url = MPLUG_WCLAP_URL,                                                                                            \
    .manual_url = "",                                                                                                  \
    .support_url = "",                                                                                                 \
    .version = MPLUG_WCLAP_VERSION,                                                                                    \
    .description = MPLUG_WCLAP_DESCRIPTION,                                                                            \
    .features = sFeatures,                                                                                             \
  };                                                                                                                   \
                                                                                                                       \
  /* Factory implementation */                                                                                         \
  static uint32_t factoryGetPluginCount(const clap_plugin_factory_t*)                                                  \
  {                                                                                                                    \
    return 1;                                                                                                          \
  }                                                                                                                    \
                                                                                                                       \
  static const clap_plugin_descriptor_t* factoryGetPluginDescriptor(const clap_plugin_factory_t*, uint32_t index)      \
  {                                                                                                                    \
    return index == 0 ? &sDescriptor : nullptr;                                                                        \
  }                                                                                                                    \
                                                                                                                       \
  static const clap_plugin_t* factoryCreatePlugin(const clap_plugin_factory_t*,                                        \
                                                  const clap_host_t* host,                                             \
                                                  const char* pluginId)                                                \
  {                                                                                                                    \
    if (!host || !pluginId)                                                                                            \
    {                                                                                                                  \
      return nullptr;                                                                                                  \
    }                                                                                                                  \
    if (std::strcmp(pluginId, sDescriptor.id) != 0)                                                                    \
    {                                                                                                                  \
      return nullptr;                                                                                                  \
    }                                                                                                                  \
    auto* plugin = new ::mplug::wclap::WClapAdapter<PluginClass>(&sDescriptor, host);                                  \
    return plugin->clapPlugin();                                                                                       \
  }                                                                                                                    \
                                                                                                                       \
  static const clap_plugin_factory_t sFactory = {                                                                      \
    .get_plugin_count = factoryGetPluginCount,                                                                         \
    .get_plugin_descriptor = factoryGetPluginDescriptor,                                                               \
    .create_plugin = factoryCreatePlugin,                                                                              \
  };                                                                                                                   \
                                                                                                                       \
  /* Entry point functions */                                                                                          \
  static bool entryInit(const char*)                                                                                   \
  {                                                                                                                    \
    return true;                                                                                                       \
  }                                                                                                                    \
                                                                                                                       \
  static void entryDeinit()                                                                                            \
  {                                                                                                                    \
  }                                                                                                                    \
                                                                                                                       \
  static const void* entryGetFactory(const char* factoryId)                                                            \
  {                                                                                                                    \
    if (std::strcmp(factoryId, CLAP_PLUGIN_FACTORY_ID) == 0)                                                           \
    {                                                                                                                  \
      return &sFactory;                                                                                                \
    }                                                                                                                  \
    return nullptr;                                                                                                    \
  }                                                                                                                    \
  }  /* end anonymous namespace */                                                                                     \
                                                                                                                       \
  /* Export the CLAP entry point - visible to WASM host */                                                             \
  extern "C" __attribute__((visibility("default"))) const clap_plugin_entry_t clap_entry = {                           \
    .clap_version = CLAP_VERSION,                                                                                      \
    .init = entryInit,                                                                                                 \
    .deinit = entryDeinit,                                                                                             \
    .get_factory = entryGetFactory,                                                                                    \
  };                                                                                                                   \
  namespace mplug::wclap::detail { inline void mplugWclapRegistered##PluginClass() {} }
