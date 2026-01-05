#pragma once

#include <mplug/mplug_plugin.h>

#include <AudioToolbox/AudioComponent.h>
#include <AudioUnit/AudioUnit.h>
#include <AudioUnit/AUComponent.h>
#include <choc/audio/choc_SampleBuffers.h>

#include <CoreFoundation/CoreFoundation.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace mplug::au
{

// Property listener entry
struct PropertyListener
{
  AudioUnitPropertyListenerProc proc;
  void* userData;
};

template<Plugin PluginType>
class AudioUnitAdapter
{
public:
  explicit AudioUnitAdapter(AudioComponentInstance instance,
                            OSType componentType = 'aufx',
                            OSType componentSubtype = '????',
                            OSType componentManufacturer = '????')
    : mInstance(instance)
    , mComponentType(componentType)
    , mComponentSubtype(componentSubtype)
    , mComponentManufacturer(componentManufacturer)
  {
    // Pre-allocate input buffers based on plugin's channel count
    const auto inputChannels = static_cast<std::size_t>(PluginType::inputChannelCount());
    mInputBuffer.resize(inputChannels * mMaxFramesPerSlice);
    mInputChannelPointers.resize(inputChannels);
  }

  ~AudioUnitAdapter() = default;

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

    mPlugin.reset();
    mInitialized = false;
    return noErr;
  }

  OSStatus reset(AudioUnitScope, AudioUnitElement)
  {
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
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element != 0) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AudioStreamBasicDescription);
          if (writable) *writable = true;
          return noErr;
        }
        if (scope == kAudioUnitScope_Output)
        {
          if (element != 0) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(AudioStreamBasicDescription);
          if (writable) *writable = true;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_SampleRate:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
          if (element != 0) return kAudioUnitErr_InvalidElement;
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = true;
          return noErr;
        }
        if (scope == kAudioUnitScope_Output)
        {
          if (element != 0) return kAudioUnitErr_InvalidElement;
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

      case kAudioUnitProperty_SupportedNumChannels:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(AUChannelInfo);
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

      case kAudioUnitProperty_TailTime:
        if (scope == kAudioUnitScope_Global)
        {
          if (dataSize) *dataSize = sizeof(Float64);
          if (writable) *writable = false;
          return noErr;
        }
        return kAudioUnitErr_InvalidScope;

      case kAudioUnitProperty_ElementCount:
        if (scope == kAudioUnitScope_Input || scope == kAudioUnitScope_Output)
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
          if (element != 0) return kAudioUnitErr_InvalidElement;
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
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
        }
        else if (scope != kAudioUnitScope_Output)
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (element != 0) return kAudioUnitErr_InvalidElement;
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

        if (scope == kAudioUnitScope_Input)
        {
          format->mChannelsPerFrame = static_cast<UInt32>(PluginType::inputChannelCount());
        }
        else
        {
          format->mChannelsPerFrame = static_cast<UInt32>(PluginType::outputChannelCount());
        }

        *dataSize = sizeof(AudioStreamBasicDescription);
        return noErr;
      }

      case kAudioUnitProperty_SampleRate:
        if (scope == kAudioUnitScope_Input)
        {
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
        }
        else if (scope != kAudioUnitScope_Output)
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (element != 0) return kAudioUnitErr_InvalidElement;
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
          default: auInfo->unit = kAudioUnitParameterUnit_Generic; break;
        }

        *dataSize = sizeof(AudioUnitParameterInfo);
        return noErr;
      }

      case kAudioUnitProperty_SupportedNumChannels:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(AUChannelInfo)) return kAudioUnitErr_InvalidPropertyValue;
        auto* channelInfo = static_cast<AUChannelInfo*>(data);
        channelInfo->inChannels = static_cast<SInt16>(PluginType::inputChannelCount());
        channelInfo->outChannels = static_cast<SInt16>(PluginType::outputChannelCount());
        *dataSize = sizeof(AUChannelInfo);
        return noErr;
      }

      case kAudioUnitProperty_Latency:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<Float64*>(data) = 0.0;
        *dataSize = sizeof(Float64);
        return noErr;

      case kAudioUnitProperty_TailTime:
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(Float64)) return kAudioUnitErr_InvalidPropertyValue;
        *static_cast<Float64*>(data) = 0.0;
        *dataSize = sizeof(Float64);
        return noErr;

      case kAudioUnitProperty_ElementCount:
        if (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output)
          return kAudioUnitErr_InvalidScope;
        if (*dataSize < sizeof(UInt32)) return kAudioUnitErr_InvalidPropertyValue;
        // Return 0 for input scope if plugin has no audio inputs (e.g., instruments)
        if (scope == kAudioUnitScope_Input && PluginType::inputChannelCount() == 0)
        {
          *static_cast<UInt32*>(data) = 0;
        }
        else
        {
          *static_cast<UInt32*>(data) = 1;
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
        preset->presetName = CFStringCreateWithCString(
          kCFAllocatorDefault,
          mCurrentPreset < 0 ? "User Preset" : "Default",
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
        CFStringRef nameValue = CFStringCreateWithCString(kCFAllocatorDefault, std::string(PluginType::name()).c_str(), kCFStringEncodingUTF8);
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

        // Store parameter values in "data" dictionary
        CFStringRef dataKey = CFSTR("data");
        CFMutableDictionaryRef paramDict = CFDictionaryCreateMutable(
          kCFAllocatorDefault, 0,
          &kCFTypeDictionaryKeyCallBacks,
          &kCFTypeDictionaryValueCallBacks
        );

        for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
        {
          char keyBuf[32];
          snprintf(keyBuf, sizeof(keyBuf), "param%zu", i);
          CFStringRef paramKey = CFStringCreateWithCString(kCFAllocatorDefault, keyBuf, kCFStringEncodingUTF8);
          Float64 value = mPlugin.getParameterValue(i);
          CFNumberRef paramValue = CFNumberCreate(kCFAllocatorDefault, kCFNumberFloat64Type, &value);
          CFDictionarySetValue(paramDict, paramKey, paramValue);
          CFRelease(paramKey);
          CFRelease(paramValue);
        }
        CFDictionarySetValue(dict, dataKey, paramDict);
        CFRelease(paramDict);

        *static_cast<CFDictionaryRef*>(data) = dict;
        *dataSize = sizeof(CFDictionaryRef);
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
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
        }
        else if (scope != kAudioUnitScope_Output)
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (element != 0) return kAudioUnitErr_InvalidElement;
        if (dataSize < sizeof(AudioStreamBasicDescription)) return kAudioUnitErr_InvalidPropertyValue;

        const auto* format = static_cast<const AudioStreamBasicDescription*>(data);

        // Validate channel count matches our declared configuration
        const auto expectedChannels = (scope == kAudioUnitScope_Input)
          ? static_cast<UInt32>(PluginType::inputChannelCount())
          : static_cast<UInt32>(PluginType::outputChannelCount());

        if (format->mChannelsPerFrame != expectedChannels)
        {
          return kAudioUnitErr_FormatNotSupported;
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
          if (PluginType::inputChannelCount() == 0) return kAudioUnitErr_InvalidScope;
        }
        else if (scope != kAudioUnitScope_Output)
        {
          return kAudioUnitErr_InvalidScope;
        }
        if (element != 0) return kAudioUnitErr_InvalidElement;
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

        // Resize input buffers
        const auto inputChannels = static_cast<std::size_t>(PluginType::inputChannelCount());
        mInputBuffer.resize(inputChannels * mMaxFramesPerSlice);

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

      case kAudioUnitProperty_SetRenderCallback:
      {
        if (scope != kAudioUnitScope_Input) return kAudioUnitErr_InvalidScope;
        if (element != 0) return kAudioUnitErr_InvalidElement;
        if (dataSize < sizeof(AURenderCallbackStruct)) return kAudioUnitErr_InvalidPropertyValue;
        const auto* cb = static_cast<const AURenderCallbackStruct*>(data);
        mRenderCallback = cb->inputProc;
        mRenderCallbackRefCon = cb->inputProcRefCon;
        return noErr;
      }

      case kAudioUnitProperty_PresentPreset:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(AUPreset)) return kAudioUnitErr_InvalidPropertyValue;
        const auto* preset = static_cast<const AUPreset*>(data);
        mCurrentPreset = preset->presetNumber;
        return noErr;
      }

      case kAudioUnitProperty_ClassInfo:
      {
        if (scope != kAudioUnitScope_Global) return kAudioUnitErr_InvalidScope;
        if (dataSize < sizeof(CFDictionaryRef)) return kAudioUnitErr_InvalidPropertyValue;

        CFDictionaryRef dict = *static_cast<const CFDictionaryRef*>(data);
        if (!dict) return kAudioUnitErr_InvalidPropertyValue;

        // Restore parameter values from the data dictionary
        CFStringRef dataKey = CFStringCreateWithCString(kCFAllocatorDefault, "data", kCFStringEncodingUTF8);
        CFDictionaryRef paramDict = static_cast<CFDictionaryRef>(CFDictionaryGetValue(dict, dataKey));
        CFRelease(dataKey);

        if (paramDict)
        {
          for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
          {
            char keyBuf[32];
            snprintf(keyBuf, sizeof(keyBuf), "param%zu", i);
            CFStringRef paramKey = CFStringCreateWithCString(kCFAllocatorDefault, keyBuf, kCFStringEncodingUTF8);
            CFNumberRef paramValue = static_cast<CFNumberRef>(CFDictionaryGetValue(paramDict, paramKey));
            CFRelease(paramKey);

            if (paramValue)
            {
              Float64 value = 0.0;
              CFNumberGetValue(paramValue, kCFNumberFloat64Type, &value);
              mPlugin.setParameterValue(i, value);
            }
          }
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

  OSStatus render(AudioUnitRenderActionFlags* actionFlags,
                  const AudioTimeStamp* timestamp,
                  UInt32 busNumber,
                  UInt32 frameCount,
                  AudioBufferList* bufferList)
  {
    if (!mInitialized)
    {
      return kAudioUnitErr_Uninitialized;
    }

    const auto inputChannels = static_cast<std::size_t>(PluginType::inputChannelCount());
    const auto outputChannels = static_cast<std::size_t>(PluginType::outputChannelCount());

    // If we have a render callback, use it to get input audio
    if (mRenderCallback)
    {
      AudioUnitRenderActionFlags flags = 0;
      OSStatus result = mRenderCallback(
        mRenderCallbackRefCon,
        &flags,
        timestamp,
        busNumber,
        frameCount,
        bufferList
      );
      if (result != noErr) return result;
    }

    // Set up input channel pointers
    for (std::size_t ch = 0; ch < inputChannels && ch < bufferList->mNumberBuffers; ++ch)
    {
      mInputChannelPointers[ch] = static_cast<float*>(bufferList->mBuffers[ch].mData);
    }

    // Set up output channel pointers
    std::vector<float*> outputChannelPointers(outputChannels);
    for (std::size_t ch = 0; ch < outputChannels && ch < bufferList->mNumberBuffers; ++ch)
    {
      outputChannelPointers[ch] = static_cast<float*>(bufferList->mBuffers[ch].mData);
    }

    // If bypassed, copy input to output
    if (mBypassed)
    {
      const auto channelsToCopy = std::min(inputChannels, outputChannels);
      for (std::size_t ch = 0; ch < channelsToCopy && ch < bufferList->mNumberBuffers; ++ch)
      {
        if (mInputChannelPointers[ch] != outputChannelPointers[ch])
        {
          std::memcpy(outputChannelPointers[ch], mInputChannelPointers[ch], frameCount * sizeof(float));
        }
      }
      // Zero any extra output channels
      for (std::size_t ch = channelsToCopy; ch < outputChannels && ch < bufferList->mNumberBuffers; ++ch)
      {
        std::memset(outputChannelPointers[ch], 0, frameCount * sizeof(float));
      }
      return noErr;
    }

    // Create CHOC buffer views
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const float* const*>(mInputChannelPointers.data()),
      static_cast<choc::buffer::ChannelCount>(inputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount)
    );

    auto outputView = choc::buffer::createChannelArrayView(
      outputChannelPointers.data(),
      static_cast<choc::buffer::ChannelCount>(outputChannels),
      static_cast<choc::buffer::FrameCount>(frameCount)
    );

    // Process audio
    mPlugin.process(inputView, outputView);

    return noErr;
  }

  PluginType& plugin() { return mPlugin; }
  const PluginType& plugin() const { return mPlugin; }

  static constexpr std::string_view pluginName() { return PluginType::name(); }
  static constexpr int inputChannels() { return PluginType::inputChannelCount(); }
  static constexpr int outputChannels() { return PluginType::outputChannelCount(); }
  static constexpr std::size_t paramCount() { return PluginType::parameterCount(); }

private:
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
  AudioComponentInstance mInstance;
  OSType mComponentType;
  OSType mComponentSubtype;
  OSType mComponentManufacturer;

  double mSampleRate = 44100.0;
  UInt32 mMaxFramesPerSlice = 1024;
  bool mInitialized = false;
  bool mBypassed = false;
  SInt32 mCurrentPreset = -1;

  // Render callback
  AURenderCallback mRenderCallback = nullptr;
  void* mRenderCallbackRefCon = nullptr;

  // Property listeners
  std::mutex mListenerMutex;
  std::map<AudioUnitPropertyID, std::vector<PropertyListener>> mPropertyListeners;

  std::vector<float> mInputBuffer;
  std::vector<float*> mInputChannelPointers;
};

} // namespace mplug::au
