#pragma once

#include "mplug_audiounit_adapter.h"

#include <AudioToolbox/AudioComponent.h>
#include <cstdlib>

namespace mplug::au
{

// Method dispatch table for AU callbacks
template<Plugin PluginType>
struct AudioUnitMethods
{
  using Adapter = AudioUnitAdapter<PluginType>;

  static OSStatus Initialize(void* self)
  {
    return getAdapter(self)->initialize();
  }

  static OSStatus Uninitialize(void* self)
  {
    return getAdapter(self)->uninitialize();
  }

  static OSStatus GetPropertyInfo(void* self,
                                   AudioUnitPropertyID property,
                                   AudioUnitScope scope,
                                   AudioUnitElement element,
                                   UInt32* dataSize,
                                   Boolean* writable)
  {
    return getAdapter(self)->getPropertyInfo(property, scope, element, dataSize, writable);
  }

  static OSStatus GetProperty(void* self,
                              AudioUnitPropertyID property,
                              AudioUnitScope scope,
                              AudioUnitElement element,
                              void* data,
                              UInt32* dataSize)
  {
    return getAdapter(self)->getProperty(property, scope, element, data, dataSize);
  }

  static OSStatus SetProperty(void* self,
                              AudioUnitPropertyID property,
                              AudioUnitScope scope,
                              AudioUnitElement element,
                              const void* data,
                              UInt32 dataSize)
  {
    return getAdapter(self)->setProperty(property, scope, element, data, dataSize);
  }

  static OSStatus GetParameter(void* self,
                               AudioUnitParameterID parameter,
                               AudioUnitScope scope,
                               AudioUnitElement element,
                               AudioUnitParameterValue* value)
  {
    return getAdapter(self)->getParameter(parameter, scope, element, value);
  }

  static OSStatus SetParameter(void* self,
                               AudioUnitParameterID parameter,
                               AudioUnitScope scope,
                               AudioUnitElement element,
                               AudioUnitParameterValue value,
                               UInt32 bufferOffset)
  {
    return getAdapter(self)->setParameter(parameter, scope, element, value, bufferOffset);
  }

  static OSStatus Render(void* self,
                         AudioUnitRenderActionFlags* actionFlags,
                         const AudioTimeStamp* timestamp,
                         UInt32 busNumber,
                         UInt32 frameCount,
                         AudioBufferList* bufferList)
  {
    return getAdapter(self)->render(actionFlags, timestamp, busNumber, frameCount, bufferList);
  }

  static OSStatus Reset(void* self, AudioUnitScope scope, AudioUnitElement element)
  {
    return getAdapter(self)->reset(scope, element);
  }

  static OSStatus AddPropertyListener(void* self,
                                      AudioUnitPropertyID property,
                                      AudioUnitPropertyListenerProc proc,
                                      void* userData)
  {
    return getAdapter(self)->addPropertyListener(property, proc, userData);
  }

  static OSStatus RemovePropertyListener(void* self,
                                         AudioUnitPropertyID property,
                                         AudioUnitPropertyListenerProc proc)
  {
    return getAdapter(self)->removePropertyListener(property, proc, nullptr);
  }

  static OSStatus RemovePropertyListenerWithUserData(void* self,
                                                     AudioUnitPropertyID property,
                                                     AudioUnitPropertyListenerProc proc,
                                                     void* userData)
  {
    return getAdapter(self)->removePropertyListener(property, proc, userData);
  }

  static OSStatus AddRenderNotify(void* self,
                                  AURenderCallback proc,
                                  void* userData)
  {
    return getAdapter(self)->addRenderNotify(proc, userData);
  }

  static OSStatus RemoveRenderNotify(void* self,
                                     AURenderCallback proc,
                                     void* userData)
  {
    return getAdapter(self)->removeRenderNotify(proc, userData);
  }

  static OSStatus ScheduleParameters(void* self,
                                     const AudioUnitParameterEvent* events,
                                     UInt32 numEvents)
  {
    return getAdapter(self)->scheduleParameters(events, numEvents);
  }

  static OSStatus MIDIEvent(void* self,
                            UInt32 status,
                            UInt32 data1,
                            UInt32 data2,
                            UInt32 offsetSampleFrame)
  {
    return getAdapter(self)->midiEvent(status, data1, data2, offsetSampleFrame);
  }

  static AudioComponentMethod Lookup(SInt16 selector)
  {
    switch (selector)
    {
      case kAudioUnitInitializeSelect: return reinterpret_cast<AudioComponentMethod>(Initialize);
      case kAudioUnitUninitializeSelect: return reinterpret_cast<AudioComponentMethod>(Uninitialize);
      case kAudioUnitGetPropertyInfoSelect: return reinterpret_cast<AudioComponentMethod>(GetPropertyInfo);
      case kAudioUnitGetPropertySelect: return reinterpret_cast<AudioComponentMethod>(GetProperty);
      case kAudioUnitSetPropertySelect: return reinterpret_cast<AudioComponentMethod>(SetProperty);
      case kAudioUnitGetParameterSelect: return reinterpret_cast<AudioComponentMethod>(GetParameter);
      case kAudioUnitSetParameterSelect: return reinterpret_cast<AudioComponentMethod>(SetParameter);
      case kAudioUnitRenderSelect: return reinterpret_cast<AudioComponentMethod>(Render);
      case kAudioUnitResetSelect: return reinterpret_cast<AudioComponentMethod>(Reset);
      case kAudioUnitAddPropertyListenerSelect: return reinterpret_cast<AudioComponentMethod>(AddPropertyListener);
      case kAudioUnitRemovePropertyListenerSelect: return reinterpret_cast<AudioComponentMethod>(RemovePropertyListener);
      case kAudioUnitRemovePropertyListenerWithUserDataSelect: return reinterpret_cast<AudioComponentMethod>(RemovePropertyListenerWithUserData);
      case kAudioUnitAddRenderNotifySelect: return reinterpret_cast<AudioComponentMethod>(AddRenderNotify);
      case kAudioUnitRemoveRenderNotifySelect: return reinterpret_cast<AudioComponentMethod>(RemoveRenderNotify);
      case kAudioUnitScheduleParametersSelect: return reinterpret_cast<AudioComponentMethod>(ScheduleParameters);
      case kMusicDeviceMIDIEventSelect:
        // Only expose MIDI for plugins that declare processesMidi()
        if constexpr (processesMidi<PluginType>())
        {
          return reinterpret_cast<AudioComponentMethod>(MIDIEvent);
        }
        return nullptr;
      default: return nullptr;
    }
  }

private:
  // Instance struct for getAdapter - must match AudioUnitFactory::Instance layout
  struct MethodsInstance
  {
    AudioComponentPlugInInterface interface;
    AudioComponentDescription desc;
    void (*destruct)(void* memory);
    const char* bundleID;
    const char* viewClassName;
    alignas(Adapter) char storage[sizeof(Adapter)];
  };

  static Adapter* getAdapter(void* self)
  {
    auto* instance = static_cast<MethodsInstance*>(self);
    return reinterpret_cast<Adapter*>(instance->storage);
  }
};

// Factory that creates AudioComponentPlugInInterface instances
template<Plugin PluginType>
class AudioUnitFactory
{
public:
  using Adapter = AudioUnitAdapter<PluginType>;
  using Methods = AudioUnitMethods<PluginType>;

  struct Instance
  {
    AudioComponentPlugInInterface interface;
    AudioComponentDescription desc;
    void (*destruct)(void* memory);
    const char* bundleID;
    const char* viewClassName;
    alignas(Adapter) char storage[sizeof(Adapter)];
  };

  static void Destruct(void* memory)
  {
    static_cast<Adapter*>(memory)->~Adapter();
  }

  static OSStatus Open(void* self, AudioComponentInstance ci)
  {
    auto* instance = static_cast<Instance*>(self);
    new (instance->storage) Adapter(
      ci,
      instance->desc.componentType,
      instance->desc.componentSubType,
      instance->desc.componentManufacturer,
      instance->bundleID,
      instance->viewClassName
    );
    return noErr;
  }

  static OSStatus Close(void* self)
  {
    auto* instance = static_cast<Instance*>(self);
    instance->destruct(instance->storage);
    std::free(self);
    return noErr;
  }

  static AudioComponentPlugInInterface* Factory(const AudioComponentDescription* desc,
                                                 const char* bundleID = nullptr,
                                                 const char* viewClassName = nullptr)
  {
    auto* instance = static_cast<Instance*>(std::malloc(sizeof(Instance)));
    if (!instance)
    {
      return nullptr;
    }

    instance->interface.Open = Open;
    instance->interface.Close = Close;
    instance->interface.Lookup = Methods::Lookup;
    instance->interface.reserved = nullptr;
    instance->desc = desc ? *desc : AudioComponentDescription{};
    instance->destruct = Destruct;
    instance->bundleID = bundleID;
    instance->viewClassName = viewClassName;

    return &instance->interface;
  }
};

} // namespace mplug::au

// Registration macro - generates the extern "C" factory function
// MPLUG_AUDIOUNIT_FULL is preferred as it enables Cocoa UI support with unique class names
#define MPLUG_AUDIOUNIT(PluginClass, FactoryName)                                              \
  static_assert(::mplug::Plugin<PluginClass>,                                                  \
                #PluginClass " must satisfy the mplug::Plugin concept");                       \
  extern "C" __attribute__((visibility("default")))                                            \
  void* FactoryName(const AudioComponentDescription* desc)                                     \
  {                                                                                            \
    return ::mplug::au::AudioUnitFactory<PluginClass>::Factory(desc);                          \
  }

// Registration macro with bundle ID (deprecated - use MPLUG_AUDIOUNIT_FULL)
#define MPLUG_AUDIOUNIT_WITH_BUNDLE_ID(PluginClass, FactoryName, BundleID)                     \
  static_assert(::mplug::Plugin<PluginClass>,                                                  \
                #PluginClass " must satisfy the mplug::Plugin concept");                       \
  extern "C" __attribute__((visibility("default")))                                            \
  void* FactoryName(const AudioComponentDescription* desc)                                     \
  {                                                                                            \
    return ::mplug::au::AudioUnitFactory<PluginClass>::Factory(desc, BundleID);                \
  }

// Full registration macro with bundle ID and view class name for Cocoa UI support
#define MPLUG_AUDIOUNIT_FULL(PluginClass, FactoryName, BundleID, ViewClassName)                \
  static_assert(::mplug::Plugin<PluginClass>,                                                  \
                #PluginClass " must satisfy the mplug::Plugin concept");                       \
  extern "C" __attribute__((visibility("default")))                                            \
  void* FactoryName(const AudioComponentDescription* desc)                                     \
  {                                                                                            \
    return ::mplug::au::AudioUnitFactory<PluginClass>::Factory(desc, BundleID, ViewClassName); \
  }
