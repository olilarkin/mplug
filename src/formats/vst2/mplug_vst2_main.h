#pragma once

#include "mplug_vst2_adapter.h"

// Export macro for VST2 entry point
#if defined(_WIN32)
  #define MPLUG_VST2_EXPORT __declspec(dllexport)
#else
  #define MPLUG_VST2_EXPORT __attribute__((visibility("default")))
#endif

// Parse version string "major.minor.patch" into integer (major * 1000000 + minor * 1000 + patch)
inline VstInt32 mplugParseVersion(const char* version)
{
  int major = 0, minor = 0, patch = 0;
  std::sscanf(version, "%d.%d.%d", &major, &minor, &patch);
  return major * 1000000 + minor * 1000 + patch;
}

// MPLUG_VST2(PluginClass, UniqueID, VendorName, Version)
//
// UniqueID: 4-char code as a CCONST, e.g., CCONST('M','P','G','n')
// VendorName: string literal
// Version: string literal, e.g., "1.0.0"
#define MPLUG_VST2(PluginClass, UniqueID, VendorName, Version)                                       \
  static_assert(mplug::Plugin<PluginClass>, "PluginClass must satisfy the mplug::Plugin concept");   \
                                                                                                     \
  extern "C" {                                                                                       \
  MPLUG_VST2_EXPORT AEffect* VSTPluginMain(audioMasterCallback hostCallback)                         \
  {                                                                                                  \
    if (!hostCallback)                                                                               \
      return nullptr;                                                                                \
    auto* adapter = new mplug::vst2::Vst2Adapter<PluginClass>(hostCallback, UniqueID);               \
    adapter->setVendorName(VendorName);                                                              \
    adapter->setVersion(mplugParseVersion(Version));                                                 \
    return adapter->getAEffect();                                                                    \
  }                                                                                                  \
  MPLUG_VST2_EXPORT AEffect* main_macho(audioMasterCallback hostCallback)                            \
  {                                                                                                  \
    return VSTPluginMain(hostCallback);                                                              \
  }                                                                                                  \
  } // extern "C"
