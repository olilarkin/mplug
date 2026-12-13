#pragma once

#include <mplug/mplug_automation.h>
#include <mplug/mplug_editor_host.h>
#include <mplug/mplug_midi.h>
#include <mplug/mplug_parameter_format.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>
#include <mplug/mplug_state.h>

#include <AudioToolbox/AudioComponent.h>
#include <AudioToolbox/AudioUnitUtilities.h>
#include <AudioUnit/AudioUnit.h>
#include <AudioUnit/AUComponent.h>
#include <AudioUnit/AudioUnitCarbonView.h>
#include <choc/audio/choc_SampleBuffers.h>
#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/MIDIServices.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <type_traits>
#include <vector>

#include "mplug_audiounit_editor.h"

namespace mplug::au
{

// Property listener entry
struct PropertyListener
{
  AudioUnitPropertyListenerProc proc;
  void* userData;
};

template<Plugin PluginType>
class AudioUnitAdapter : public MPlugAUEditorHost, public mplug::EditorHost
{
  using Sample = SampleTypeOf<PluginType>;

public:
  explicit AudioUnitAdapter(AudioComponentInstance instance,
                            OSType componentType = 'aufx',
                            OSType componentSubtype = 0x3F3F3F3F,
                            OSType componentManufacturer = 0x3F3F3F3F,
                            const char* bundleID = nullptr,
                            const char* viewClassName = nullptr)
    : mInstance(instance)
    , mComponentType(componentType)
    , mComponentSubtype(componentSubtype)
    , mComponentManufacturer(componentManufacturer)
    , mBundleID(bundleID ? bundleID : "")
    , mViewClassName(viewClassName ? viewClassName : "")
  {
    MPLUG_RTSAN_INIT();

    allocateScratchBuffers();

    // Pre-size the host->UI parameter queue so the render thread never allocates.
    mEditorParamFifo.reset(mplug::kEditorParameterQueueCapacity);

    // Likewise the incoming MIDI queue and the per-block event list it drains into
    if constexpr (processesMidi<PluginType>())
    {
      mMidiInputFifo.reset(kMidiInputQueueCapacity);
      mMidiEvents.reserve(kMidiInputQueueCapacity);
    }
  }

  ~AudioUnitAdapter() override
  {
    destroyEditor();
    *mHostAlive = false;
  }

  // Non-copyable
  AudioUnitAdapter(const AudioUnitAdapter&) = delete;
  AudioUnitAdapter& operator=(const AudioUnitAdapter&) = delete;

  OSStatus initialize()
  {
    if (mInitialized)
    {
      return noErr;
    }

    mPlugin.prepare(mSampleRate, static_cast<int>(mMaxFramesPerSlice));
    mInitialized = true;
    return noErr;
  }

  OSStatus uninitialize()
  {
    if (!mInitialized)
    {
      return noErr;
    }

    mAutomation.clear();
    mPlugin.reset();
    mInitialized = false;
    return noErr;
  }

  OSStatus reset(AudioUnitScope, AudioUnitElement)
  {
    mAutomation.clear();
    mPlugin.reset();
    return noErr;
  }

  OSStatus getPropertyInfo(AudioUnitPropertyID property,
                           AudioUnitScope scope,
                           AudioUnitElement element,
                           UInt32* dataSize,
                           Boolean* writable)
  {
    switch (property)
    {
      case kAudioUnitProperty_StreamFormat:
        if (scope == kAudioUnitScope_Input)
        {
          // Instruments with no audio inputs have no input buses
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AudioStreamBasicDescription);
          if (writable) *writable = true;
          return noErr;
        }
        if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AudioStreamBasicDescription);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_SampleRate:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = true;
          return noErr;
        }
        if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_MaximumFramesPerSlice:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(UInt32);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_ParameterList:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = static_cast<UInt32>(PluginType::parameterCount() * sizeof(AudioUnitParameterID));
          if (writable) *writable = false;
          return noErr;
        }
        // Return empty list for other scopes
        if (dataSize) *dataSize = 0;
        if (writable) *writable = false;
        return noErr;

      case kAudioUnitProperty_ParameterInfo:
        if (scope == kAudioUnitScope_Global)
        {
          if (element >= PluginType::parameterCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AudioUnitParameterInfo);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_ParameterStringFromValue:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize) *dataSize = sizeof(AudioUnitParameterStringFromValue);
        if (writable) *writable = false;
        return noErr;

      case kAudioUnitProperty_ParameterValueFromString:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize) *dataSize = sizeof(AudioUnitParameterValueFromString);
        if (writable) *writable = false;
        return noErr;

      case kAudioUnitProperty_SupportedNumChannels:
        if (scope == kAudioUnitScope_Global)
        {
          // Count configurations: 1 for required-only, +1 for each optional bus variation
          const auto numConfigs = countChannelConfigurations();
          if (dataSize) *dataSize = static_cast<UInt32>(numConfigs * sizeof(AUChannelInfo));
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_Latency:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_HostCallbacks:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(HostCallbackInfo);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_TailTime:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_ElementCount:
        // Global, Input and Output scopes all have a defined element count.
        // (Global always has exactly one element — hosts enumerate it to find
        // parameters; returning an error here breaks AU parameter listeners.)
        if (scope == kAudioUnitScope_Global || scope == kAudioUnitScope_Input ||
            scope == kAudioUnitScope_Output)
        {
          if (dataSize) *dataSize = sizeof(UInt32);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_BypassEffect:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(UInt32);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_SetRenderCallback:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AURenderCallbackStruct);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_PresentPreset:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(AUPreset);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_ClassInfo:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(CFDictionaryRef);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_MIDIOutputCallbackInfo:
        if constexpr (generatesMidi<PluginType>())
        {
          if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
          if (dataSize) *dataSize = sizeof(CFArrayRef);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidProperty;

      case kAudioUnitProperty_MIDIOutputCallback:
        if constexpr (generatesMidi<PluginType>())
        {
          if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
          if (dataSize) *dataSize = sizeof(AUMIDIOutputCallbackStruct);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidProperty;

      case kAudioUnitProperty_CocoaUI:
        if constexpr (mplug::hasEditor<PluginType>())
        {
          if (scope == kAudioUnitScope_Global)
          {
            if (dataSize) *dataSize = sizeof(AudioUnitCocoaViewInfo);
            if (writable) *writable = false;
            return noErr;
          }
        }
        return kAudioUnitErr_InvalidProperty;

      case kMPlugEditorHostPropertyID:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(void*);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      default:
        break;
    }

    return kAudioUnitErr_InvalidProperty;
  }

  OSStatus getProperty(AudioUnitPropertyID property,
                       AudioUnitScope scope,
                       AudioUnitElement element,
                       void* data,
                       UInt32* dataSize)
  {
    switch (property)
    {
      case kAudioUnitProperty_StreamFormat:
      {
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (*dataSize < sizeof(AudioStreamBasicDescription))
          return kAudioUnitErr_InvalidPropertyValue;

        auto* format = static_cast<AudioStreamBasicDescription*>(data);
        std::memset(format, 0, sizeof(AudioStreamBasicDescription));

        format->mSampleRate = mSampleRate;
        format->mFormatID = kAudioFormatLinearPCM;
        format->mFormatFlags = static_cast<AudioFormatFlags>(kAudioFormatFlagsNativeFloatPacked) | static_cast<AudioFormatFlags>(kAudioFormatFlagIsNonInterleaved);
        format->mBytesPerPacket = sizeof(float);
        format->mFramesPerPacket = 1;
        format->mBytesPerFrame = sizeof(float);
        format->mBitsPerChannel = 32;

        if constexpr (hasFlexibleChannels<PluginType>())
        {
          // Return actual active channel count for flexible plugins
          if (scope == kAudioUnitScope_Input)
          {
            format->mChannelsPerFrame = static_cast<UInt32>(mActiveInputChannels);
          }
          else
          {
            format->mChannelsPerFrame = static_cast<UInt32>(mActiveOutputChannels);
          }
        }
        else
        {
          if (scope == kAudioUnitScope_Input)
          {
            format->mChannelsPerFrame = static_cast<UInt32>(PluginType::inputBusInfo(element).channelCount);
          }
          else
          {
            format->mChannelsPerFrame = static_cast<UInt32>(PluginType::outputBusInfo(element).channelCount);
          }
        }

        *dataSize = sizeof(AudioStreamBasicDescription);
        return noErr;
      }

      case kAudioUnitProperty_SampleRate:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (*dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<Float64*>(data) = mSampleRate;
        *dataSize = sizeof(Float64);
        return noErr;

      case kAudioUnitProperty_MaximumFramesPerSlice:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<UInt32*>(data) = mMaxFramesPerSlice;
        *dataSize = sizeof(UInt32);
        return noErr;

      case kAudioUnitProperty_ParameterList:
      {
        if (scope != kAudioUnitScope_Global)
        {
          // Return empty list for non-global scopes
          *dataSize = 0;
          return noErr;
        }
        const auto paramCount = PluginType::parameterCount();
        const auto requiredSize = static_cast<UInt32>(paramCount * sizeof(AudioUnitParameterID));
        if (*dataSize < requiredSize) return kAudioUnitErr_InvalidPropertyValue;

        auto* paramIds = static_cast<AudioUnitParameterID*>(data);
        for (std::size_t i = 0; i < paramCount; ++i)
        {
          paramIds[i] = static_cast<AudioUnitParameterID>(i);
        }
        *dataSize = requiredSize;
        return noErr;
      }

      case kAudioUnitProperty_ParameterInfo:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(AudioUnitParameterInfo)) return kAudioUnitErr_InvalidPropertyValue;

        const auto paramIndex = static_cast<std::size_t>(element);
        if (paramIndex >= PluginType::parameterCount()) return kAudioUnitErr_InvalidElement;

        const auto info = PluginType::parameterInfo(paramIndex);
        auto* auInfo = static_cast<AudioUnitParameterInfo*>(data);
        std::memset(auInfo, 0, sizeof(AudioUnitParameterInfo));

        // Create CFString name
        auInfo->cfNameString = CFStringCreateWithCString(
          kCFAllocatorDefault,
          std::string(info.name).c_str(),
          kCFStringEncodingUTF8
        );

        auInfo->minValue = static_cast<AudioUnitParameterValue>(info.minValue);
        auInfo->maxValue = static_cast<AudioUnitParameterValue>(info.maxValue);
        auInfo->defaultValue = static_cast<AudioUnitParameterValue>(info.defaultValue);

        auInfo->flags = kAudioUnitParameterFlag_IsReadable
                      | kAudioUnitParameterFlag_IsWritable
                      | kAudioUnitParameterFlag_HasCFNameString;

        if (info.isAutomatable())
        {
          auInfo->flags |= kAudioUnitParameterFlag_IsHighResolution;
        }

        // Set unit
        switch (info.unit)
        {
          case ParameterUnit::Decibels: auInfo->unit = kAudioUnitParameterUnit_Decibels; break;
          case ParameterUnit::Percent: auInfo->unit = kAudioUnitParameterUnit_Percent; break;
          case ParameterUnit::Hertz: auInfo->unit = kAudioUnitParameterUnit_Hertz; break;
          case ParameterUnit::Seconds: auInfo->unit = kAudioUnitParameterUnit_Seconds; break;
          case ParameterUnit::Milliseconds: auInfo->unit = kAudioUnitParameterUnit_Milliseconds; break;
          case ParameterUnit::Samples: auInfo->unit = kAudioUnitParameterUnit_SampleFrames; break;
          case ParameterUnit::Semitones: auInfo->unit = kAudioUnitParameterUnit_RelativeSemiTones; break;
          case ParameterUnit::Cents: auInfo->unit = kAudioUnitParameterUnit_Cents; break;
          case ParameterUnit::Octaves: auInfo->unit = kAudioUnitParameterUnit_Octaves; break;
          case ParameterUnit::Ratio: auInfo->unit = kAudioUnitParameterUnit_Ratio; break;
          default: auInfo->unit = kAudioUnitParameterUnit_Generic; break;
        }

        *dataSize = sizeof(AudioUnitParameterInfo);
        return noErr;
      }

      case kAudioUnitProperty_ParameterStringFromValue:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(AudioUnitParameterStringFromValue)) return kAudioUnitErr_InvalidPropertyValue;

        auto* sfv = static_cast<AudioUnitParameterStringFromValue*>(data);
        const auto paramIndex = static_cast<std::size_t>(sfv->inParamID);
        if (paramIndex >= PluginType::parameterCount()) return kAudioUnitErr_InvalidElement;

        // Use the supplied value if present, otherwise the current value.
        const double value = sfv->inValue ? static_cast<double>(*sfv->inValue)
                                          : mPlugin.getParameterValue(paramIndex);
        char buf[64];
        formatParameterDisplay(paramIndex, value, buf);
        sfv->outString = CFStringCreateWithCString(kCFAllocatorDefault, buf, kCFStringEncodingUTF8);

        *dataSize = sizeof(AudioUnitParameterStringFromValue);
        return noErr;
      }

      case kAudioUnitProperty_ParameterValueFromString:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(AudioUnitParameterValueFromString)) return kAudioUnitErr_InvalidPropertyValue;

        auto* vfs = static_cast<AudioUnitParameterValueFromString*>(data);
        const auto paramIndex = static_cast<std::size_t>(vfs->inParamID);
        if (paramIndex >= PluginType::parameterCount()) return kAudioUnitErr_InvalidElement;

        char buf[256];
        double value = 0.0;
        if (!vfs->inString || !CFStringGetCString(vfs->inString, buf, sizeof(buf), kCFStringEncodingUTF8) ||
            !parseAndClampParameterValue(buf, PluginType::parameterInfo(paramIndex), value))
        {
          return kAudioUnitErr_InvalidPropertyValue;
        }
        vfs->outValue = static_cast<AudioUnitParameterValue>(value);

        *dataSize = sizeof(AudioUnitParameterValueFromString);
        return noErr;
      }

      case kAudioUnitProperty_SupportedNumChannels:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;

        auto* channelInfo = static_cast<AUChannelInfo*>(data);

        // Flexible channel plugins report n×n: any channel count, input must equal output
        if constexpr (hasFlexibleChannels<PluginType>())
        {
          channelInfo[0].inChannels = -1;
          channelInfo[0].outChannels = -2;
          *dataSize = sizeof(AUChannelInfo);
          return noErr;
        }

        // Generate channel configurations (required buses first, then add optional)
        UInt32 configIndex = 0;

        // First config: required input channels only
        SInt16 requiredInputCh = 0;
        for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
        {
          const auto info = PluginType::inputBusInfo(i);
          if (!info.isOptional())
          {
            requiredInputCh += static_cast<SInt16>(info.channelCount);
          }
        }

        SInt16 requiredOutputCh = 0;
        for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
        {
          const auto info = PluginType::outputBusInfo(i);
          if (!info.isOptional())
          {
            requiredOutputCh += static_cast<SInt16>(info.channelCount);
          }
        }

        // Configuration with required buses only
        if (configIndex * sizeof(AUChannelInfo) < *dataSize)
        {
          channelInfo[configIndex].inChannels = requiredInputCh;
          channelInfo[configIndex].outChannels = requiredOutputCh;
          configIndex++;
        }

        // Configuration with all buses (if different from required-only)
        const auto totalIn = static_cast<SInt16>(totalInputChannels<PluginType>());
        const auto totalOut = static_cast<SInt16>(totalOutputChannels<PluginType>());
        if ((totalIn != requiredInputCh || totalOut != requiredOutputCh) &&
            configIndex * sizeof(AUChannelInfo) < *dataSize)
        {
          channelInfo[configIndex].inChannels = totalIn;
          channelInfo[configIndex].outChannels = totalOut;
          configIndex++;
        }

        *dataSize = static_cast<UInt32>(configIndex * sizeof(AUChannelInfo));
        return noErr;
      }

      case kAudioUnitProperty_Latency:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        {
          const auto sampleRate = mSampleRate > 0.0 ? mSampleRate : 44100.0;
          *static_cast<Float64*>(data) = static_cast<Float64>(latency<PluginType>()) / sampleRate;
        }
        *dataSize = sizeof(Float64);
        return noErr;

      case kAudioUnitProperty_TailTime:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<Float64*>(data) = static_cast<Float64>(tailSeconds(mPlugin));
        *dataSize = sizeof(Float64);
        return noErr;

      case kAudioUnitProperty_HostCallbacks:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(HostCallbackInfo)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<HostCallbackInfo*>(data) = mHostCallbacks;
        *dataSize = sizeof(HostCallbackInfo);
        return noErr;

      case kAudioUnitProperty_ElementCount:
        if (*dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        if (scope == kAudioUnitScope_Global)
        {
          // Exactly one global element (element 0). Hosts enumerate this scope
          // to discover parameters; without it AU parameter listeners fail.
          *static_cast<UInt32*>(data) = 1;
        }
        else if (scope == kAudioUnitScope_Input)
        {
          *static_cast<UInt32*>(data) = static_cast<UInt32>(PluginType::inputBusCount());
        }
        else if (scope == kAudioUnitScope_Output)
        {
          *static_cast<UInt32*>(data) = static_cast<UInt32>(PluginType::outputBusCount());
        }
        else
        {
          return kAudioUnitErr_InvalidScope;
        }
        *dataSize = sizeof(UInt32);
        return noErr;

      case kAudioUnitProperty_BypassEffect:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<UInt32*>(data) = mBypassed ? 1 : 0;
        *dataSize = sizeof(UInt32);
        return noErr;

      case kAudioUnitProperty_PresentPreset:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(AUPreset)) return kAudioUnitErr_InvalidPropertyValue;
        auto* preset = static_cast<AUPreset*>(data);
        preset->presetNumber = mCurrentPreset;
        // Use stored preset name if set, otherwise use default name
        const char* nameToUse = mPresetName.empty()
          ? (mCurrentPreset < 0 ? "User Preset" : "Default")
          : mPresetName.c_str();
        preset->presetName = CFStringCreateWithCString(
          kCFAllocatorDefault,
          nameToUse,
          kCFStringEncodingUTF8
        );
        *dataSize = sizeof(AUPreset);
        return noErr;
      }

      case kAudioUnitProperty_ClassInfo:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(CFDictionaryRef)) return kAudioUnitErr_InvalidPropertyValue;

        // Create a state dictionary with AU-required keys
        CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
          kCFAllocatorDefault, 0,
          &kCFTypeDictionaryKeyCallBacks,
          &kCFTypeDictionaryValueCallBacks
        );

        // AU required keys - must use exact names from AudioUnitProperties.h
        // kAUPresetNameKey = "name"
        CFStringRef nameKey = CFSTR("name");
        // Use stored preset name if set, otherwise use plugin name as default
        const std::string& presetNameToUse = mPresetName.empty() ? std::string(PluginType::name()) : mPresetName;
        CFStringRef nameValue = CFStringCreateWithCString(kCFAllocatorDefault, presetNameToUse.c_str(), kCFStringEncodingUTF8);
        CFDictionarySetValue(dict, nameKey, nameValue);
        CFRelease(nameValue);

        // kAUPresetVersionKey = "version"
        CFStringRef versionKey = CFSTR("version");
        SInt32 version = 0;
        CFNumberRef versionValue = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &version);
        CFDictionarySetValue(dict, versionKey, versionValue);
        CFRelease(versionValue);

        // kAUPresetTypeKey = "type" (component type)
        CFStringRef typeKey = CFSTR("type");
        SInt32 typeValue = static_cast<SInt32>(mComponentType);
        CFNumberRef typeNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &typeValue);
        CFDictionarySetValue(dict, typeKey, typeNum);
        CFRelease(typeNum);

        // kAUPresetSubtypeKey = "subtype" (component subtype)
        CFStringRef subtypeKey = CFSTR("subtype");
        SInt32 subtypeValue = static_cast<SInt32>(mComponentSubtype);
        CFNumberRef subtypeNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &subtypeValue);
        CFDictionarySetValue(dict, subtypeKey, subtypeNum);
        CFRelease(subtypeNum);

        // kAUPresetManufacturerKey = "manufacturer"
        CFStringRef mfrKey = CFSTR("manufacturer");
        SInt32 mfrValue = static_cast<SInt32>(mComponentManufacturer);
        CFNumberRef mfrNum = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &mfrValue);
        CFDictionarySetValue(dict, mfrKey, mfrNum);
        CFRelease(mfrNum);

        // Store plugin state as binary data
        auto blob = mplug::serializeState(mPlugin);
        CFDataRef stateData = CFDataCreate(kCFAllocatorDefault, blob.data(), static_cast<CFIndex>(blob.size()));
        CFDictionarySetValue(dict, CFSTR("mplug_state"), stateData);
        CFRelease(stateData);

        *static_cast<CFDictionaryRef*>(data) = dict;
        *dataSize = sizeof(CFDictionaryRef);
        return noErr;
      }

      case kAudioUnitProperty_MIDIOutputCallbackInfo:
      {
        // The names of our MIDI outputs; the host owns (and releases) the array
        if constexpr (generatesMidi<PluginType>())
        {
          if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
          if (*dataSize < sizeof(CFArrayRef)) return kAudioUnitErr_InvalidPropertyValue;
          CFStringRef outputName = CFSTR("MIDI Out");
          *static_cast<CFArrayRef*>(data) =
            CFArrayCreate(kCFAllocatorDefault, reinterpret_cast<const void**>(&outputName), 1, &kCFTypeArrayCallBacks);
          *dataSize = sizeof(CFArrayRef);
          return noErr;
        }
        return kAudioUnitErr_InvalidProperty;
      }

      case kAudioUnitProperty_CocoaUI:
      {
        if constexpr (mplug::hasEditor<PluginType>())
        {
          if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
          if (*dataSize < sizeof(AudioUnitCocoaViewInfo)) return kAudioUnitErr_InvalidPropertyValue;

          auto* viewInfo = static_cast<AudioUnitCocoaViewInfo*>(data);

          // Find the bundle using the bundle identifier (like iPlug2 does)
          CFBundleRef bundle = nullptr;
          if (!mBundleID.empty())
          {
            CFStringRef bundleIDStr = CFStringCreateWithCString(kCFAllocatorDefault, mBundleID.c_str(), kCFStringEncodingUTF8);
            bundle = CFBundleGetBundleWithIdentifier(bundleIDStr);
            CFRelease(bundleIDStr);
          }

          if (bundle)
          {
            viewInfo->mCocoaAUViewBundleLocation = CFBundleCopyBundleURL(bundle);
          }
          else
          {
            // Fallback: Find the bundle using dladdr
            Dl_info info;
            if (dladdr(static_cast<const void*>(this), &info) && info.dli_fname)
            {
              CFStringRef pathStr = CFStringCreateWithCString(kCFAllocatorDefault, info.dli_fname, kCFStringEncodingUTF8);
              CFURLRef libURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, pathStr, kCFURLPOSIXPathStyle, false);
              CFRelease(pathStr);

              if (libURL)
              {
                // Go up: MacOS -> Contents -> .component bundle
                CFURLRef macosURL = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, libURL);
                CFURLRef contentsURL = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, macosURL);
                CFURLRef bundleURL = CFURLCreateCopyDeletingLastPathComponent(kCFAllocatorDefault, contentsURL);

                CFRelease(libURL);
                CFRelease(macosURL);
                CFRelease(contentsURL);

                viewInfo->mCocoaAUViewBundleLocation = bundleURL;
              }
            }
          }

          if (!viewInfo->mCocoaAUViewBundleLocation)
          {
            // Last resort fallback
            viewInfo->mCocoaAUViewBundleLocation = CFBundleCopyBundleURL(CFBundleGetMainBundle());
          }

          viewInfo->mCocoaAUViewClass[0] = CFStringCreateWithCString(
            kCFAllocatorDefault,
            mViewClassName.empty() ? "MPlugAUCocoaViewFactory" : mViewClassName.c_str(),
            kCFStringEncodingUTF8
          );

          *dataSize = sizeof(AudioUnitCocoaViewInfo);
          return noErr;
        }
        return kAudioUnitErr_InvalidProperty;
      }

      case kMPlugEditorHostPropertyID:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(void*)) return kAudioUnitErr_InvalidPropertyValue;

        // Return pointer to this adapter as the editor host
        *static_cast<MPlugAUEditorHost**>(data) = static_cast<MPlugAUEditorHost*>(this);
        *dataSize = sizeof(void*);
        return noErr;
      }

      default:
        break;
    }

    return kAudioUnitErr_InvalidProperty;
  }

  OSStatus setProperty(AudioUnitPropertyID property,
                       AudioUnitScope scope,
                       AudioUnitElement element,
                       const void* data,
                       UInt32 dataSize)
  {
    switch (property)
    {
      case kAudioUnitProperty_StreamFormat:
      {
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (dataSize < sizeof(AudioStreamBasicDescription)) return kAudioUnitErr_InvalidPropertyValue;

        const auto* format = static_cast<const AudioStreamBasicDescription*>(data);

        // For flexible channel plugins, accept any channel count and track it
        if constexpr (hasFlexibleChannels<PluginType>())
        {
          if (scope == kAudioUnitScope_Input)
          {
            mActiveInputChannels = format->mChannelsPerFrame;
          }
          else
          {
            mActiveOutputChannels = format->mChannelsPerFrame;
          }
        }
        else
        {
          // Fixed channel plugins: validate channel count matches our declared configuration
          const auto expectedChannels = (scope == kAudioUnitScope_Input)
            ? static_cast<UInt32>(PluginType::inputBusInfo(element).channelCount)
            : static_cast<UInt32>(PluginType::outputBusInfo(element).channelCount);

          if (format->mChannelsPerFrame != expectedChannels)
          {
            return kAudioUnitErr_FormatNotSupported;
          }
        }

        mSampleRate = format->mSampleRate;
        if (mInitialized)
        {
          mPlugin.prepare(mSampleRate, static_cast<int>(mMaxFramesPerSlice));
        }
        notifyPropertyListeners(property, scope, element);
        return noErr;
      }

      case kAudioUnitProperty_SampleRate:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else if (scope == kAudioUnitScope_Output)
        {
          if (element >= PluginType::outputBusCount()) return kAudioUnitErr_InvalidElement;
        }
        else
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        mSampleRate = *static_cast<const Float64*>(data);
        if (mInitialized)
        {
          mPlugin.prepare(mSampleRate, static_cast<int>(mMaxFramesPerSlice));
        }
        return noErr;

      case kAudioUnitProperty_MaximumFramesPerSlice:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        mMaxFramesPerSlice = *static_cast<const UInt32*>(data);

        allocateScratchBuffers();

        if (mInitialized)
        {
          mPlugin.prepare(mSampleRate, static_cast<int>(mMaxFramesPerSlice));
        }
        notifyPropertyListeners(property, scope, element);
        return noErr;
      }

      case kAudioUnitProperty_BypassEffect:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        mBypassed = (*static_cast<const UInt32*>(data) != 0);
        return noErr;

      case kAudioUnitProperty_HostCallbacks:
      {
        // The host hands us its tempo / musical position / transport state
        // callbacks, which render() queries each block. Older hosts pass a
        // shorter struct (no transportStateProc2), so copy only what was given.
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        HostCallbackInfo callbacks = {};
        std::memcpy(&callbacks, data, std::min(static_cast<std::size_t>(dataSize), sizeof(HostCallbackInfo)));
        mHostCallbacks = callbacks;
        return noErr;
      }

      case kAudioUnitProperty_SetRenderCallback:
      {
        if (scope != kAudioUnitScope_Input) return kAudioUnitErr_InvalidScope;
        if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
        if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        if (dataSize < sizeof(AURenderCallbackStruct)) return kAudioUnitErr_InvalidPropertyValue;
        const auto* cb = static_cast<const AURenderCallbackStruct*>(data);
        // For now, we only support single main bus render callback
        // Multi-bus support will store per-bus callbacks
        if (element == 0)
        {
          mRenderCallback = cb->inputProc;
          mRenderCallbackRefCon = cb->inputProcRefCon;
          // Clear connection when render callback is set
          mConnectedUnit = nullptr;
        }
        return noErr;
      }

      case kAudioUnitProperty_MIDIOutputCallback:
        // The host hands us the callback that render() sends generated MIDI to
        if constexpr (generatesMidi<PluginType>())
        {
          if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
          if (dataSize < sizeof(AUMIDIOutputCallbackStruct)) return kAudioUnitErr_InvalidPropertyValue;
          mMidiOutputCallback = *static_cast<const AUMIDIOutputCallbackStruct*>(data);
          return noErr;
        }
        return kAudioUnitErr_InvalidProperty;

      case kAudioUnitProperty_MakeConnection:
      {
        if (scope != kAudioUnitScope_Input) return kAudioUnitErr_InvalidScope;
        if (PluginType::inputBusCount() == 0) return kAudioUnitErr_InvalidScope;
        if (element >= PluginType::inputBusCount()) return kAudioUnitErr_InvalidElement;
        if (dataSize < sizeof(AudioUnitConnection)) return kAudioUnitErr_InvalidPropertyValue;
        const auto* connection = static_cast<const AudioUnitConnection*>(data);

        if (element == 0)
        {
          if (connection->sourceAudioUnit)
          {
            mConnectedUnit = connection->sourceAudioUnit;
            mConnectedOutputBus = connection->sourceOutputNumber;
            // Clear render callback when connection is made
            mRenderCallback = nullptr;
            mRenderCallbackRefCon = nullptr;
          }
          else
          {
            // Null sourceAudioUnit means disconnect
            mConnectedUnit = nullptr;
          }
        }
        return noErr;
      }

      case kAudioUnitProperty_PresentPreset:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(AUPreset)) return kAudioUnitErr_InvalidPropertyValue;
        const auto* preset = static_cast<const AUPreset*>(data);
        mCurrentPreset = preset->presetNumber;
        // Store the preset name if provided
        if (preset->presetName)
        {
          char nameBuf[256];
          if (CFStringGetCString(preset->presetName, nameBuf, sizeof(nameBuf), kCFStringEncodingUTF8))
          {
            mPresetName = nameBuf;
          }
        }
        return noErr;
      }

      case kAudioUnitProperty_ClassInfo:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(CFDictionaryRef)) return kAudioUnitErr_InvalidPropertyValue;

        CFDictionaryRef dict = *static_cast<const CFDictionaryRef*>(data);
        if (!dict) return kAudioUnitErr_InvalidPropertyValue;

        // Extract and store the preset name
        CFStringRef nameKey = CFSTR("name");
        CFStringRef nameValue = static_cast<CFStringRef>(CFDictionaryGetValue(dict, nameKey));
        if (nameValue && CFGetTypeID(nameValue) == CFStringGetTypeID())
        {
          char nameBuf[256];
          if (CFStringGetCString(nameValue, nameBuf, sizeof(nameBuf), kCFStringEncodingUTF8))
          {
            mPresetName = nameBuf;
          }
        }

        // Restore plugin state from binary data
        CFDataRef stateData = static_cast<CFDataRef>(CFDictionaryGetValue(dict, CFSTR("mplug_state")));
        if (stateData && CFGetTypeID(stateData) == CFDataGetTypeID())
        {
          const auto* bytes = CFDataGetBytePtr(stateData);
          const auto length = static_cast<std::size_t>(CFDataGetLength(stateData));
          mplug::deserializeState(mPlugin, bytes, length);
          mEditorNeedsFullRefresh.store(true);  // editor re-reads all params
        }
        return noErr;
      }

      default:
        break;
    }

    return kAudioUnitErr_InvalidProperty;
  }

  OSStatus getParameter(AudioUnitParameterID parameter,
                        AudioUnitScope scope,
                        AudioUnitElement,
                        AudioUnitParameterValue* value)
  {
    if (scope != kAudioUnitScope_Global)
      return kAudioUnitErr_InvalidScope;

    const auto paramIndex = static_cast<std::size_t>(parameter);
    if (paramIndex >= PluginType::parameterCount())
    {
      return kAudioUnitErr_InvalidParameter;
    }

    *value = static_cast<AudioUnitParameterValue>(mPlugin.getParameterValue(paramIndex));
    return noErr;
  }

  OSStatus setParameter(AudioUnitParameterID parameter,
                        AudioUnitScope scope,
                        AudioUnitElement,
                        AudioUnitParameterValue value,
                        UInt32)
  {
    if (scope != kAudioUnitScope_Global)
      return kAudioUnitErr_InvalidScope;

    const auto paramIndex = static_cast<std::size_t>(parameter);
    if (paramIndex >= PluginType::parameterCount())
    {
      return kAudioUnitErr_InvalidParameter;
    }

    mPlugin.setParameterValue(paramIndex, static_cast<double>(value));
    mEditorParamFifo.push({paramIndex, static_cast<double>(value)});  // host -> UI
    return noErr;
  }

  // Queue parameter changes for the next render() at their offsets into it.
  // Hosts call this on the render thread just before render(), so the queue
  // needs no locking. A ramp is given again for every buffer it spans, with a
  // negative start offset once it has begun, so each one is queued as a step to
  // the ramp's value where it enters this buffer and a ramp from there.
  OSStatus scheduleParameters(const AudioUnitParameterEvent* events, UInt32 numEvents)
  {
    for (UInt32 i = 0; i < numEvents; ++i)
    {
      const auto& event = events[i];

      // Only handle global scope parameters
      if (event.scope != kAudioUnitScope_Global)
        continue;

      const auto paramIndex = static_cast<std::size_t>(event.parameter);
      if (paramIndex >= PluginType::parameterCount())
        continue;

      if (event.eventType == kParameterEvent_Immediate)
      {
        const auto value = static_cast<double>(event.eventValues.immediate.value);
        mAutomation.addEvent(event.eventValues.immediate.bufferOffset, paramIndex, value);
        mEditorParamFifo.push({paramIndex, value});  // host -> UI
      }
      else if (event.eventType == kParameterEvent_Ramped)
      {
        const auto& ramp = event.eventValues.ramp;
        const auto startValue = static_cast<double>(ramp.startValue);
        const auto endValue = static_cast<double>(ramp.endValue);
        const auto rampStart = static_cast<int64_t>(ramp.startBufferOffset);
        const auto rampEnd = rampStart + static_cast<int64_t>(ramp.durationInFrames);
        const auto offset = std::max<int64_t>(rampStart, 0);

        if (offset >= rampEnd)
        {
          mAutomation.addEvent(static_cast<uint32_t>(offset), paramIndex, endValue);
        }
        else
        {
          const double fraction = static_cast<double>(offset - rampStart) / static_cast<double>(ramp.durationInFrames);
          mAutomation.addEvent(static_cast<uint32_t>(offset), paramIndex, startValue + (endValue - startValue) * fraction);
          mAutomation.addEvent(static_cast<uint32_t>(offset), paramIndex, endValue, static_cast<uint32_t>(rampEnd - offset));
        }
        mEditorParamFifo.push({paramIndex, endValue});  // host -> UI
      }
    }
    return noErr;
  }

  OSStatus midiEvent(UInt32 status, UInt32 data1, UInt32 data2, UInt32 offsetSampleFrame)
  {
    // The host calls this once per incoming message, normally on the render
    // thread just ahead of the render() the message belongs to. Queue it
    // lock-free; render() drains the queue and hands the events to process().
    // Messages MidiEvent cannot represent, and any beyond the queue's capacity,
    // are dropped.
    if constexpr (processesMidi<PluginType>())
    {
      if (const auto event = MidiEvent::fromBytes(static_cast<uint8_t>(status), static_cast<uint8_t>(data1), static_cast<uint8_t>(data2),
                                                  static_cast<int32_t>(offsetSampleFrame)))
      {
        mMidiInputFifo.push(*event);
      }
    }
    return noErr;
  }

  OSStatus addPropertyListener(AudioUnitPropertyID property,
                               AudioUnitPropertyListenerProc proc,
                               void* userData)
  {
    std::lock_guard<std::mutex> lock(mListenerMutex);
    mPropertyListeners[property].push_back({proc, userData});
    return noErr;
  }

  OSStatus removePropertyListener(AudioUnitPropertyID property,
                                  AudioUnitPropertyListenerProc proc,
                                  void* userData)
  {
    std::lock_guard<std::mutex> lock(mListenerMutex);
    auto it = mPropertyListeners.find(property);
    if (it != mPropertyListeners.end())
    {
      auto& listeners = it->second;
      listeners.erase(
        std::remove_if(listeners.begin(), listeners.end(),
          [proc, userData](const PropertyListener& listener) {
            return listener.proc == proc && listener.userData == userData;
          }),
        listeners.end()
      );
    }
    return noErr;
  }

  OSStatus addRenderNotify(AURenderCallback proc, void* userData)
  {
    if (!proc) return kAudioUnitErr_InvalidParameter;
    updateRenderNotifyCallbacks([proc, userData](std::vector<RenderNotify>& callbacks) {
      callbacks.push_back({proc, userData});
    });
    return noErr;
  }

  OSStatus removeRenderNotify(AURenderCallback proc, void* userData)
  {
    updateRenderNotifyCallbacks([proc, userData](std::vector<RenderNotify>& callbacks) {
      std::erase_if(callbacks, [proc, userData](const RenderNotify& notify) {
        return notify.proc == proc && notify.userData == userData;
      });
    });
    return noErr;
  }

  OSStatus render(AudioUnitRenderActionFlags* actionFlags,
                  const AudioTimeStamp* timestamp,
                  UInt32 busNumber,
                  UInt32 frameCount,
                  AudioBufferList* bufferList)
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

    if (!mInitialized)
    {
      return kAudioUnitErr_Uninitialized;
    }

    if (!bufferList || bufferList->mNumberBuffers == 0)
    {
      return kAudioUnitErr_InvalidPropertyValue;
    }

    // Reject rendering more frames than the maximum configured slice size
    if (frameCount > mMaxFramesPerSlice)
    {
      return kAudioUnitErr_TooManyFramesToProcess;
    }

    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    const auto numBuffers = static_cast<std::size_t>(bufferList->mNumberBuffers);

    // Output channel count is determined by the output bufferList
    const auto usableOutputChannels = std::min(maxOutputChannels, numBuffers);

    // For output buffers: ensure we have valid pointers
    for (std::size_t ch = 0; ch < usableOutputChannels; ++ch)
    {
      if (bufferList->mBuffers[ch].mData == nullptr)
      {
        // Allocate from our scratch buffer for output
        bufferList->mBuffers[ch].mData = mInputBuffer.data() + (ch * mMaxFramesPerSlice);
        bufferList->mBuffers[ch].mDataByteSize = frameCount * sizeof(float);
      }
    }

    // For input: use the same number of channels as output when in-place,
    // or create a separate buffer for different channel counts
    // The actual input channel count is determined by what the host is providing
    const auto actualInputChannels = std::min(maxInputChannels, usableOutputChannels);
    const bool needsSeparateInputBuffer = (actualInputChannels != usableOutputChannels) && (actualInputChannels > 0);

    // Stack-allocate an AudioBufferList for input (max 8 channels for now)
    constexpr std::size_t kMaxInputChannels = 8;
    struct {
      UInt32 mNumberBuffers;
      AudioBuffer mBuffers[kMaxInputChannels];
    } inputBufferList;

    AudioBufferList* inputBufList = nullptr;
    if (needsSeparateInputBuffer && actualInputChannels <= kMaxInputChannels)
    {
      inputBufList = reinterpret_cast<AudioBufferList*>(&inputBufferList);
      inputBufList->mNumberBuffers = static_cast<UInt32>(actualInputChannels);
      for (std::size_t ch = 0; ch < actualInputChannels; ++ch)
      {
        // Use scratch buffer offset by output channels to avoid overlap
        inputBufList->mBuffers[ch].mNumberChannels = 1;
        inputBufList->mBuffers[ch].mDataByteSize = frameCount * sizeof(float);
        inputBufList->mBuffers[ch].mData = mInputBuffer.data() + ((maxOutputChannels + ch) * mMaxFramesPerSlice);
      }
    }
    else if (actualInputChannels > 0)
    {
      // Same channel count or no separate buffer needed - use output bufferList
      inputBufList = bufferList;
    }

    // Get input audio: either via render callback or connected AU
    if (actualInputChannels > 0 && inputBufList)
    {
      if (mRenderCallback)
      {
        AudioUnitRenderActionFlags flags = 0;
        OSStatus result = mRenderCallback(
          mRenderCallbackRefCon,
          &flags,
          timestamp,
          busNumber,
          frameCount,
          inputBufList
        );
        if (result != noErr) return result;
      }
      else if (mConnectedUnit)
      {
        OSStatus result = AudioUnitRender(
          mConnectedUnit,
          actionFlags,
          timestamp,
          mConnectedOutputBus,
          frameCount,
          inputBufList
        );
        if (result != noErr) return result;
      }
    }

    // Set up float pointers from host buffers (on the stack: render() must not allocate)
    std::array<float*, kMaxPointerChannels> hostInputPointers{};
    for (std::size_t ch = 0; ch < actualInputChannels && inputBufList; ++ch)
    {
      hostInputPointers[ch] = static_cast<float*>(inputBufList->mBuffers[ch].mData);
    }

    std::array<float*, kMaxPointerChannels> hostOutputPointers{};
    for (std::size_t ch = 0; ch < usableOutputChannels; ++ch)
    {
      hostOutputPointers[ch] = static_cast<float*>(bufferList->mBuffers[ch].mData);
    }

    callRenderNotifyCallbacks(kAudioUnitRenderAction_PreRender, timestamp, busNumber, frameCount, bufferList);

    // Collect the MIDI the host queued for this render cycle. This comes after
    // the input pull and the pre-render notifications, either of which a host
    // may use to deliver MIDI for the block about to be processed.
    collectMidiInput(frameCount);

    // Hand the host transport (tempo, play state, song position) to the plugin
    if constexpr (receivesTransport<PluginType>())
    {
      mAutomation.setTransport(makeTransportInfo());
    }

    // Process audio
    mAutomation.setSampleRate(mSampleRate);
    if (!mBypassed)
    {
      if constexpr (std::is_same_v<Sample, float>)
      {
        // Float plugin — zero-copy path
        auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const float* const*>(hostInputPointers.data()),
          static_cast<choc::buffer::ChannelCount>(actualInputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        auto outputView = choc::buffer::createChannelArrayView(
          hostOutputPointers.data(),
          static_cast<choc::buffer::ChannelCount>(usableOutputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        mAutomation.process(inputView, outputView, MidiEventsView{mMidiEvents});
      }
      else
      {
        // Double plugin — convert float→double, process, convert double→float
        const auto frames = static_cast<std::size_t>(frameCount);

        // The conversion buffers were sized for every channel at
        // mMaxFramesPerSlice by allocateScratchBuffers(), and frameCount was
        // checked against it above, so nothing is allocated here.
        // Convert float input to double
        for (std::size_t ch = 0; ch < actualInputChannels; ++ch)
        {
          auto* dst = mConvInputBuffer.data() + ch * frames;
          mConvInputPointers[ch] = dst;
          for (std::size_t i = 0; i < frames; ++i)
            dst[i] = static_cast<double>(hostInputPointers[ch][i]);
        }

        // Zero output conversion buffer
        for (std::size_t ch = 0; ch < usableOutputChannels; ++ch)
        {
          auto* dst = mConvOutputBuffer.data() + ch * frames;
          mConvOutputPointers[ch] = dst;
          std::fill_n(dst, frames, 0.0);
        }

        auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const double* const*>(mConvInputPointers.data()),
          static_cast<choc::buffer::ChannelCount>(actualInputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        auto outputView = choc::buffer::createChannelArrayView(
          mConvOutputPointers.data(),
          static_cast<choc::buffer::ChannelCount>(usableOutputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount)
        );

        mAutomation.process(inputView, outputView, MidiEventsView{mMidiEvents});

        // Convert double output back to float
        for (std::size_t ch = 0; ch < usableOutputChannels; ++ch)
        {
          const auto* src = mConvOutputBuffer.data() + ch * frames;
          for (std::size_t i = 0; i < frames; ++i)
            hostOutputPointers[ch][i] = static_cast<float>(src[i]);
        }
      }

      // Send the plugin's generated MIDI to the host
      sendMidiOutput(timestamp, frameCount);
    }
    else if (actualInputChannels > 0)
    {
      // Bypass: copy input to output (as many channels as possible)
      const auto channelsToCopy = std::min(actualInputChannels, usableOutputChannels);
      for (std::size_t ch = 0; ch < channelsToCopy; ++ch)
      {
        if (hostInputPointers[ch] != hostOutputPointers[ch])
        {
          std::memcpy(hostOutputPointers[ch], hostInputPointers[ch], frameCount * sizeof(float));
        }
      }
      // Zero extra output channels
      for (std::size_t ch = channelsToCopy; ch < usableOutputChannels; ++ch)
      {
        std::memset(hostOutputPointers[ch], 0, frameCount * sizeof(float));
      }
    }

    // Parameters follow the host even when the plugin was not processed (bypass)
    mAutomation.applyPendingEvents();

    callRenderNotifyCallbacks(kAudioUnitRenderAction_PostRender, timestamp, busNumber, frameCount, bufferList);

    return noErr;
  }

  PluginType& plugin() { return mPlugin; }
  const PluginType& plugin() const { return mPlugin; }

  static constexpr std::string_view pluginName() { return PluginType::name(); }
  static constexpr std::size_t inputBusCount() { return PluginType::inputBusCount(); }
  static constexpr std::size_t outputBusCount() { return PluginType::outputBusCount(); }
  static constexpr int inputChannels() { return totalInputChannels<PluginType>(); }
  static constexpr int outputChannels() { return totalOutputChannels<PluginType>(); }
  static constexpr std::size_t paramCount() { return PluginType::parameterCount(); }

  //--- mplug::EditorHost (called on the UI/message thread) ---
  // AU parameter values are plain (un-normalized), matching the plugin, so no
  // conversion is needed here.
  void beginParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount())
      notifyHostParameterEvent(index, kAudioUnitEvent_BeginParameterChangeGesture);
  }

  void performParameterEdit(std::size_t index, double plainValue) override
  {
    if (index >= PluginType::parameterCount())
      return;

    mPlugin.setParameterValue(index, plainValue);   // DSP follows immediately
    notifyHostParameterEvent(index, kAudioUnitEvent_ParameterValueChange);  // host display + automation
  }

  void endParameterGesture(std::size_t index) override
  {
    if (index < PluginType::parameterCount())
      notifyHostParameterEvent(index, kAudioUnitEvent_EndParameterChangeGesture);
  }

  bool popParameterChange(mplug::ParameterChange& out) override
  {
    return mEditorParamFifo.pop(out);
  }

  bool consumeFullRefresh() override { return mEditorNeedsFullRefresh.exchange(false); }

  mplug::EditorHost* getEditorHost() { return this; }

  // MPlugAUEditorHost interface implementation
  bool hasEditor() const override
  {
    return mplug::hasEditor<PluginType>();
  }

  void* createEditor(void* parentView) override
  {
    if constexpr (mplug::hasEditor<PluginType>())
    {
      // Hand the plugin its upward channel to the host before building the editor.
      // Hosts (e.g. REAPER) can request a replacement view before releasing the
      // old one. Destroy the previous editor first, or it leaks with its timers
      // still running — and once the AU is disposed those fire into freed memory.
      if (mEditorView)
      {
        destroyEditor();
      }

      if constexpr (requires(PluginType& p) { p.setEditorHost(static_cast<mplug::EditorHost*>(nullptr)); })
      {
        mPlugin.setEditorHost(getEditorHost());
      }
      mEditorView = mPlugin.createEditor(parentView, WindowType::Cocoa);
      return mEditorView;
    }
    return nullptr;
  }

  void destroyEditor() override
  {
    if constexpr (mplug::hasEditor<PluginType>())
    {
      if (mEditorView)
      {
        mPlugin.destroyEditor();
        mEditorView = nullptr;
      }
    }
  }

  std::shared_ptr<const bool> hostAliveFlag() const override
  {
    return mHostAlive;
  }

  void onCocoaViewReleased(void* viewHandle) override
  {
    // Ignore stale releases: if the host already opened a replacement view,
    // mEditorView belongs to that newer view and must stay alive.
    if (mEditorView && mEditorView == viewHandle)
    {
      destroyEditor();
    }
  }

  int getDefaultEditorWidth() const override
  {
    if constexpr (mplug::hasEditor<PluginType>())
    {
      return PluginType::defaultEditorSize().width;
    }
    return 400;
  }

  int getDefaultEditorHeight() const override
  {
    if constexpr (mplug::hasEditor<PluginType>())
    {
      return PluginType::defaultEditorSize().height;
    }
    return 300;
  }

  bool editorResizable() const override
  {
    return mplug::editorResizable<PluginType>();
  }

  void onEditorResize(int width, int height) override
  {
    if constexpr (mplug::hasEditor<PluginType>())
    {
      if constexpr (requires(PluginType& p) { p.onEditorResize(int{}, int{}); })
      {
        mPlugin.onEditorResize(width, height);
      }
    }
  }

private:
  // Size the scratch and double-conversion buffers for every channel at
  // mMaxFramesPerSlice. Called from the constructor and when the host changes
  // kAudioUnitProperty_MaximumFramesPerSlice - never from render().
  void allocateScratchBuffers()
  {
    const auto inputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto outputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputBuffer.resize((inputChannels + outputChannels) * mMaxFramesPerSlice);

    if constexpr (!std::is_same_v<Sample, float>)
    {
      mConvInputBuffer.resize(inputChannels * mMaxFramesPerSlice);
      mConvOutputBuffer.resize(outputChannels * mMaxFramesPerSlice);
      mConvInputPointers.resize(inputChannels);
      mConvOutputPointers.resize(outputChannels);
    }
  }

  // Render notify callbacks are double-buffered so render() can read them
  // without a lock. A writer (add/removeRenderNotify, on any non-audio thread)
  // edits a copy in the inactive slot, publishes it, then waits for any
  // render() that may still be reading the old slot. The wait means the slot
  // is free for the next edit, and that once removeRenderNotify() returns the
  // removed callback is never called again, so the host can free its userData.
  template <typename Edit>
  void updateRenderNotifyCallbacks(Edit&& edit)
  {
    std::lock_guard<std::mutex> lock(mRenderNotifyWriterMutex);
    const auto active = mActiveRenderNotifySlot.load();
    const auto inactive = 1 - active;
    mRenderNotifySlots[inactive] = mRenderNotifySlots[active];
    edit(mRenderNotifySlots[inactive]);
    mActiveRenderNotifySlot.store(inactive);
    while (mRenderNotifyReading.load())
    {
      std::this_thread::yield();
    }
  }

  void callRenderNotifyCallbacks(AudioUnitRenderActionFlags phase,
                                 const AudioTimeStamp* timestamp,
                                 UInt32 busNumber,
                                 UInt32 frameCount,
                                 AudioBufferList* bufferList) noexcept
  {
    mRenderNotifyReading.store(true);
    for (const auto& notify : mRenderNotifySlots[mActiveRenderNotifySlot.load()])
    {
      AudioUnitRenderActionFlags flags = phase;
      notify.proc(notify.userData, &flags, timestamp, busNumber, frameCount, bufferList);
    }
    mRenderNotifyReading.store(false);
  }

  // Send the events generated by the last process() call to the host's MIDI
  // output callback (kAudioUnitProperty_MIDIOutputCallback). Each event goes out
  // as its own single-packet list, timestamped with its sample offset in the
  // block, which needs no CoreMIDI list-building calls on the audio thread.
  void sendMidiOutput(const AudioTimeStamp* timestamp, UInt32 frameCount) noexcept
  {
    if constexpr (generatesMidi<PluginType>())
    {
      if (mMidiOutputCallback.midiOutputCallback == nullptr)
        return;

      for (const auto& event : mAutomation.midiOutput())
      {
        const auto bytes = toMidiBytes(event);
        if (bytes.size == 0)
          continue;

        MIDIPacketList packetList;
        packetList.numPackets = 1;
        packetList.packet[0].timeStamp = static_cast<MIDITimeStamp>(clampSampleOffset(event.sampleOffset, frameCount));
        packetList.packet[0].length = bytes.size;
        for (std::size_t i = 0; i < bytes.size; ++i)
          packetList.packet[0].data[i] = bytes.data[i];

        mMidiOutputCallback.midiOutputCallback(mMidiOutputCallback.userData, timestamp, 0, &packetList);
      }
    }
  }

  static constexpr std::size_t countChannelConfigurations()
  {
    // Flexible channel plugins report a single {-1, -2} configuration
    if constexpr (hasFlexibleChannels<PluginType>())
    {
      return 1;
    }

    // Count optional buses
    bool hasOptionalInputBus = false;
    bool hasOptionalOutputBus = false;

    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      if (PluginType::inputBusInfo(i).isOptional())
      {
        hasOptionalInputBus = true;
        break;
      }
    }

    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      if (PluginType::outputBusInfo(i).isOptional())
      {
        hasOptionalOutputBus = true;
        break;
      }
    }

    // If we have optional buses, we report 2 configs: required-only and all buses
    return (hasOptionalInputBus || hasOptionalOutputBus) ? 2 : 1;
  }

  // Query the host callbacks (kAudioUnitProperty_HostCallbacks) and convert the
  // result to mplug's format-neutral TransportInfo. Each field is only filled in
  // when the host supplied the callback and it succeeded. Called from render().
  TransportInfo makeTransportInfo() const noexcept
  {
    TransportInfo info;
    const auto& host = mHostCallbacks;

    if (host.beatAndTempoProc)
    {
      Float64 currentBeat = 0.0;
      Float64 currentTempo = 0.0;
      if (host.beatAndTempoProc(host.hostUserData, &currentBeat, &currentTempo) == noErr)
      {
        info.positionBeats = currentBeat;
        info.tempo = currentTempo;
      }
    }

    if (host.musicalTimeLocationProc)
    {
      UInt32 deltaSampleOffsetToNextBeat = 0;
      Float32 timeSignatureNumerator = 0.0f;
      UInt32 timeSignatureDenominator = 0;
      Float64 currentMeasureDownBeat = 0.0;
      if (host.musicalTimeLocationProc(host.hostUserData, &deltaSampleOffsetToNextBeat, &timeSignatureNumerator,
                                       &timeSignatureDenominator, &currentMeasureDownBeat) == noErr)
      {
        info.timeSignature = TimeSignature{static_cast<int>(timeSignatureNumerator), static_cast<int>(timeSignatureDenominator)};
        info.barStartBeats = currentMeasureDownBeat;
      }
    }

    Boolean isPlaying = false;
    Boolean isRecording = false;
    Boolean transportStateChanged = false;
    Boolean isCycling = false;
    Float64 currentSampleInTimeLine = 0.0;
    Float64 cycleStartBeat = 0.0;
    Float64 cycleEndBeat = 0.0;
    bool haveTransportState = false;

    if (host.transportStateProc2)
    {
      haveTransportState = host.transportStateProc2(host.hostUserData, &isPlaying, &isRecording, &transportStateChanged,
                                                    &currentSampleInTimeLine, &isCycling, &cycleStartBeat, &cycleEndBeat) == noErr;
    }
    else if (host.transportStateProc)
    {
      haveTransportState = host.transportStateProc(host.hostUserData, &isPlaying, &transportStateChanged, &currentSampleInTimeLine,
                                                   &isCycling, &cycleStartBeat, &cycleEndBeat) == noErr;
    }

    if (haveTransportState)
    {
      info.isPlaying = isPlaying;
      info.isRecording = isRecording;
      info.isLooping = isCycling;
      info.positionSamples = static_cast<int64_t>(currentSampleInTimeLine);
      if (mSampleRate > 0.0)
      {
        info.positionSeconds = currentSampleInTimeLine / mSampleRate;
      }
      info.loopStartBeats = cycleStartBeat;
      info.loopEndBeats = cycleEndBeat;
    }

    return info;
  }

  // Format a parameter's plain value as a display string WITHOUT the unit label
  // (the host appends the unit from AudioUnitParameterInfo). Used by
  // kAudioUnitProperty_ParameterStringFromValue, which hosts (e.g. Ableton Live)
  // query to render the parameter readout.
  void formatParameterDisplay(std::size_t index, double value, std::span<char> buffer) const
  {
    formatParameterValue(PluginType::parameterInfo(index), value, buffer, UnitLabel::Omit);
  }

  // Tell the host (and any parameter listeners) about a UI-originated parameter
  // value change or gesture, so automation records correctly.
  void notifyHostParameterEvent(std::size_t index, AudioUnitEventType eventType)
  {
    AudioUnitEvent event{};
    event.mEventType = eventType;
    event.mArgument.mParameter.mAudioUnit = mInstance;
    event.mArgument.mParameter.mParameterID = static_cast<AudioUnitParameterID>(index);
    event.mArgument.mParameter.mScope = kAudioUnitScope_Global;
    event.mArgument.mParameter.mElement = 0;
    AUEventListenerNotify(nullptr, nullptr, &event);
  }

  // Move the MIDI queued by midiEvent() into this block's event list, clamping
  // each sample offset into the block. Runs every render() - bypassed or not -
  // so stale events never pile up in the queue.
  void collectMidiInput(UInt32 frameCount) noexcept
  {
    if constexpr (processesMidi<PluginType>())
    {
      mMidiEvents.clear();

      const auto lastFrame = frameCount > 0 ? static_cast<int32_t>(frameCount - 1) : 0;

      MidiEvent event;
      while (mMidiEvents.size() < mMidiEvents.capacity() && mMidiInputFifo.pop(event))
      {
        event.sampleOffset = std::clamp(event.sampleOffset, 0, lastFrame);
        mMidiEvents.push_back(event);
      }
    }
  }

  void notifyPropertyListeners(AudioUnitPropertyID property,
                               AudioUnitScope scope,
                               AudioUnitElement element)
  {
    std::lock_guard<std::mutex> lock(mListenerMutex);
    auto it = mPropertyListeners.find(property);
    if (it != mPropertyListeners.end())
    {
      for (const auto& listener : it->second)
      {
        listener.proc(listener.userData, mInstance, property, scope, element);
      }
    }
  }

  PluginType mPlugin;
  AutomationProcessor<PluginType> mAutomation{mPlugin};  // Applies parameter changes at their sample offsets

  // host -> UI parameter sync (drained by the editor's UI-thread poll timer).
  // Producer is the render thread (setParameter/scheduleParameters); state
  // restore only sets the refresh flag.
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::ParameterChange> mEditorParamFifo;
  std::atomic<bool> mEditorNeedsFullRefresh{false};

  AudioComponentInstance mInstance;
  OSType mComponentType;
  OSType mComponentSubtype;
  OSType mComponentManufacturer;
  std::string mBundleID;
  std::string mViewClassName;

  double mSampleRate = 44100.0;
  UInt32 mMaxFramesPerSlice = 1024;
  bool mInitialized = false;
  bool mBypassed = false;
  HostCallbackInfo mHostCallbacks = {};  // Tempo / position / transport callbacks set by the host
  SInt32 mCurrentPreset = -1;
  std::string mPresetName;  // Stored preset name for ClassInfo

  // Current active channel counts (may be less than total if optional buses aren't connected)
  std::size_t mActiveInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
  std::size_t mActiveOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());

  // Render callback
  AURenderCallback mRenderCallback = nullptr;
  void* mRenderCallbackRefCon = nullptr;

  // AU connection (alternative to render callback)
  AudioUnit mConnectedUnit = nullptr;
  UInt32 mConnectedOutputBus = 0;

  // MIDI output callback set by the host
  AUMIDIOutputCallbackStruct mMidiOutputCallback = {};

  // Property listeners
  std::mutex mListenerMutex;
  std::map<AudioUnitPropertyID, std::vector<PropertyListener>> mPropertyListeners;

  // Render notify callbacks
  struct RenderNotify
  {
    AURenderCallback proc;
    void* userData;
  };
  std::mutex mRenderNotifyWriterMutex;  // Serialises writers only; render() never takes it
  std::array<std::vector<RenderNotify>, 2> mRenderNotifySlots;
  std::atomic<int> mActiveRenderNotifySlot{0};
  std::atomic<bool> mRenderNotifyReading{false};

  // Stack pointer arrays in render() need at least one element even for
  // plugins with no inputs (or outputs)
  static constexpr std::size_t kMaxPointerChannels =
    std::max<std::size_t>({1, static_cast<std::size_t>(totalInputChannels<PluginType>()), static_cast<std::size_t>(totalOutputChannels<PluginType>())});

  std::vector<float> mInputBuffer;

  // Incoming MIDI: midiEvent() pushes, render() drains into mMidiEvents, which
  // is the event list handed to process() for the current block.
  static constexpr std::size_t kMidiInputQueueCapacity = 1024;
  choc::fifo::SingleReaderSingleWriterFIFO<MidiEvent> mMidiInputFifo;
  std::vector<MidiEvent> mMidiEvents;

  // Conversion buffers for double plugins (AUv2 host provides float only)
  std::vector<Sample> mConvInputBuffer;
  std::vector<Sample> mConvOutputBuffer;
  std::vector<const Sample*> mConvInputPointers;
  std::vector<Sample*> mConvOutputPointers;

  // Editor view handle
  void* mEditorView = nullptr;

  // Shared with the Cocoa view (see MPlugAUEditorHost::hostAliveFlag): flipped
  // to false in the destructor so a view the host releases after disposing the
  // AU doesn't call back into freed memory.
  const std::shared_ptr<bool> mHostAlive = std::make_shared<bool>(true);
};

} // namespace mplug::au
