#pragma once

#include "mplug_aax_adapter.h"
#include "mplug_aax_gui.h"

#include "AAX_ICollection.h"
#include "AAX_IEffectDescriptor.h"
#include "AAX_CMonolithicParameters.h"

/**
 * MPLUG_AAX - Main entry point macro for AAX plugins
 *
 * This macro generates GetEffectDescriptions() which is the AAX entry point.
 * Uses AAX_CMonolithicParameters::StaticDescribe for context setup.
 *
 * @param PluginClass     The mplug plugin class that satisfies mplug::Plugin concept
 * @param ManufacturerID  4-char manufacturer ID (e.g., 'MPlg')
 * @param ProductID       4-char product ID (e.g., 'MPGn')
 * @param TypeID          4-char plugin type ID (e.g., 'gain')
 * @param Category        AAX_EPlugInCategory bitmask
 * @param PluginName      Display name string
 * @param VendorName      Vendor name string
 * @param VersionString   Version string (e.g., "1.0.0")
 */
#define MPLUG_AAX(PluginClass, ManufacturerID, ProductID, TypeID, Category, PluginName, VendorName, \
                  VersionString)                                                                    \
                                                                                                    \
  static_assert(::mplug::Plugin<PluginClass>,                                                      \
                #PluginClass " must satisfy the mplug::Plugin concept");                            \
                                                                                                    \
  AAX_Result GetEffectDescriptions(AAX_ICollection* outCollection)                                  \
  {                                                                                                 \
    AAX_Result result = AAX_SUCCESS;                                                                \
    AAX_IEffectDescriptor* effectDescriptor = outCollection->NewDescriptor();                       \
    if (!effectDescriptor)                                                                          \
    {                                                                                               \
      return AAX_ERROR_NULL_OBJECT;                                                                 \
    }                                                                                               \
                                                                                                    \
    /* Add plugin names (multiple lengths for different display contexts) */                        \
    effectDescriptor->AddName(PluginName);                                                          \
                                                                                                    \
    /* Add category */                                                                              \
    effectDescriptor->AddCategory(Category);                                                        \
                                                                                                    \
    /* Setup using AAX_CMonolithicParameters convenience layer */                                   \
    AAX_SInstrumentSetupInfo setupInfo;                                                             \
    setupInfo.mManufacturerID = ManufacturerID;                                                     \
    setupInfo.mProductID = ProductID;                                                               \
    setupInfo.mPluginID = TypeID;                                                                   \
    setupInfo.mAudiosuiteID = TypeID;                                                               \
    setupInfo.mCanBypass = true;                                                                    \
    setupInfo.mMultiMonoSupport = false;                                                            \
                                                                                                    \
    /* Configure I/O from plugin definition */                                                      \
    if constexpr (PluginClass::inputBusCount() > 0)                                                \
    {                                                                                               \
      setupInfo.mInputStemFormat =                                                                  \
        ::mplug::aax::channelCountToStemFormat(PluginClass::inputBusInfo(0).channelCount);         \
    }                                                                                               \
    else                                                                                            \
    {                                                                                               \
      setupInfo.mInputStemFormat = AAX_eStemFormat_None;                                            \
    }                                                                                               \
                                                                                                    \
    if constexpr (PluginClass::outputBusCount() > 0)                                               \
    {                                                                                               \
      setupInfo.mOutputStemFormat =                                                                 \
        ::mplug::aax::channelCountToStemFormat(PluginClass::outputBusInfo(0).channelCount);        \
    }                                                                                               \
    else                                                                                            \
    {                                                                                               \
      setupInfo.mOutputStemFormat = AAX_eStemFormat_Mono;                                           \
    }                                                                                               \
                                                                                                    \
    /* Configure MIDI */                                                                            \
    setupInfo.mNeedsInputMIDI = ::mplug::processesMidi<PluginClass>();                             \
    if (setupInfo.mNeedsInputMIDI)                                                                  \
    {                                                                                               \
      setupInfo.mInputMIDINodeName = PluginName;                                                    \
      setupInfo.mInputMIDIChannelMask = 0xFFFF;                                                     \
    }                                                                                               \
                                                                                                    \
    setupInfo.mNeedsTransport = true;                                                               \
                                                                                                    \
    /* Register the processing context */                                                           \
    result = AAX_CMonolithicParameters::StaticDescribe(effectDescriptor, setupInfo);                \
    if (result != AAX_SUCCESS)                                                                      \
    {                                                                                               \
      return result;                                                                                \
    }                                                                                               \
                                                                                                    \
    /* Register data model factory */                                                               \
    effectDescriptor->AddProcPtr(                                                                   \
      reinterpret_cast<void*>(::mplug::aax::AaxAdapter<PluginClass>::Create),                      \
      kAAX_ProcPtrID_Create_EffectParameters);                                                     \
                                                                                                    \
    /* Register GUI factory (if plugin has editor) */                                               \
    if constexpr (::mplug::hasEditor<PluginClass>())                                               \
    {                                                                                               \
      effectDescriptor->AddProcPtr(                                                                 \
        reinterpret_cast<void*>(::mplug::aax::AaxEffectGUI<PluginClass>::Create),                  \
        kAAX_ProcPtrID_Create_EffectGUI);                                                          \
    }                                                                                               \
                                                                                                    \
    /* Add effect to collection */                                                                  \
    outCollection->AddEffect(PluginName, effectDescriptor);                                        \
    outCollection->SetManufacturerName(VendorName);                                                \
    outCollection->AddPackageName(PluginName);                                                     \
                                                                                                    \
    /* Parse version string to AAX version number */                                                \
    {                                                                                               \
      unsigned int major = 1, minor = 0, patch = 0;                                                \
      std::sscanf(VersionString, "%u.%u.%u", &major, &minor, &patch);                             \
      const uint32_t versionNum = (major << 16) | (minor << 8) | patch;                           \
      outCollection->SetPackageVersion(versionNum);                                                \
    }                                                                                               \
                                                                                                    \
    return AAX_SUCCESS;                                                                             \
  }
