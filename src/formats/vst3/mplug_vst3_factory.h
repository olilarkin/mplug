#pragma once

#include "mplug_vst3_adapter.h"

#include <pluginterfaces/base/fplatform.h>
#include <pluginterfaces/base/funknown.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/vsttypes.h>
#include <public.sdk/source/main/pluginfactory.h>

// VST3 SDK version string
#ifndef kVstVersionString
#define kVstVersionString "VST 3.8.0"
#endif

// Helper macro to create FUID from 4 uint32 values
#define MPLUG_FUID(a, b, c, d) \
  {                           \
    a, b, c, d                \
  }

/**
 * MPLUG_VST3 - Main entry point macro for VST3 plugins
 *
 * This macro generates all the necessary VST3 factory code and entry points.
 * It should be used in a single .cpp file per plugin.
 *
 * @param PluginClass   The mplug plugin class that satisfies mplug::Plugin concept
 * @param PluginCid     The unique class ID (FUID) for this plugin - use MPLUG_FUID(a,b,c,d)
 * @param PluginName    Display name of the plugin (C string)
 * @param PluginCategory VST3 subcategory string (e.g., "Fx", "Instrument", "Fx|Dynamics")
 * @param PluginVersion Version string (e.g., "1.0.0")
 * @param VendorName    Company/vendor name
 * @param VendorUrl     Company website URL
 * @param VendorEmail   Company email
 */
#define MPLUG_VST3(PluginClass, PluginCid, PluginName, PluginCategory, PluginVersion, VendorName, \
                   VendorUrl, VendorEmail)                                                        \
                                                                                                  \
  static_assert(::mplug::Plugin<PluginClass>,                                                     \
                #PluginClass " must satisfy the mplug::Plugin concept");                          \
                                                                                                  \
  namespace                                                                                       \
  {                                                                                               \
  static Steinberg::FUnknown* createPluginInstance(void*)                                         \
  {                                                                                               \
    auto* adapter = new ::mplug::vst3::Vst3Adapter<PluginClass>();                                \
    return static_cast<Steinberg::Vst::IAudioProcessor*>(adapter);                                \
  }                                                                                               \
  }                                                                                               \
                                                                                                  \
  BEGIN_FACTORY_DEF(VendorName, VendorUrl, VendorEmail)                                           \
                                                                                                  \
  DEF_CLASS2(INLINE_UID_FROM_FUID(Steinberg::FUID PluginCid),                                     \
             Steinberg::PClassInfo::kManyInstances, kVstAudioEffectClass, PluginName,             \
             Steinberg::Vst::kDistributable, PluginCategory, PluginVersion,                       \
             kVstVersionString, createPluginInstance)                                             \
                                                                                                  \
  END_FACTORY

/**
 * MPLUG_VST3_INSTRUMENT - Entry point macro for VST3 instrument plugins
 *
 * Same as MPLUG_VST3 but with instrument-appropriate category.
 */
#define MPLUG_VST3_INSTRUMENT(PluginClass, PluginCid, PluginName, PluginVersion, VendorName,    \
                              VendorUrl, VendorEmail)                                           \
  MPLUG_VST3(PluginClass, PluginCid, PluginName, "Instrument|Synth", PluginVersion, VendorName, \
             VendorUrl, VendorEmail)

/**
 * MPLUG_VST3_EFFECT - Entry point macro for VST3 effect plugins
 *
 * Same as MPLUG_VST3 but with effect-appropriate category.
 */
#define MPLUG_VST3_EFFECT(PluginClass, PluginCid, PluginName, PluginVersion, VendorName, \
                          VendorUrl, VendorEmail)                                        \
  MPLUG_VST3(PluginClass, PluginCid, PluginName, "Fx", PluginVersion, VendorName, VendorUrl, VendorEmail)
