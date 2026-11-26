#pragma once

#import "MPlugAUAudioUnit.h"
#import "MPlugAUViewController.h"
#import "mplug_auv3_adapter.h"

#import <AVFAudio/AVFAudio.h>
#import <CoreAudioKit/AUViewController.h>

#include <mplug/mplug_parameter_format.h>

#include <memory>

#if !__has_feature(objc_arc)
#error This file must be compiled with ARC. Use -fobjc-arc flag
#endif

// Helper to create AUAudioUnitPreset
static inline AUAudioUnitPreset* MPlugNewAUPreset(NSInteger number, NSString* name)
{
  AUAudioUnitPreset* preset = [[AUAudioUnitPreset alloc] init];
  preset.number = number;
  preset.name = name;
  return preset;
}

// Helper to get AudioChannelLayoutTag for channel count
static inline AudioChannelLayoutTag MPlugLayoutTagForChannelCount(int channels)
{
  switch (channels)
  {
    case 1: return kAudioChannelLayoutTag_Mono;
    case 2: return kAudioChannelLayoutTag_Stereo;
    case 4: return kAudioChannelLayoutTag_Quadraphonic;
    case 6: return kAudioChannelLayoutTag_AudioUnit_5_1;
    case 8: return kAudioChannelLayoutTag_AudioUnit_7_1;
    default: return kAudioChannelLayoutTag_DiscreteInOrder | static_cast<UInt32>(channels);
  }
}

// Macro to generate the AUAudioUnit and AUViewController classes for a plugin
#define MPLUG_AUV3(PluginClass, AudioUnitClassName, ViewControllerClassName)                                                      \
                                                                                                                                   \
using PluginAdapter = mplug::auv3::AUv3Adapter<PluginClass>;                                                                       \
                                                                                                                                   \
@interface AudioUnitClassName : MPlugAUAudioUnitBase                                                                               \
@end                                                                                                                               \
                                                                                                                                   \
@implementation AudioUnitClassName                                                                                                 \
{                                                                                                                                  \
  std::unique_ptr<PluginAdapter> mAdapter;                                                                                         \
  std::vector<mplug::auv3::BufferedInputBus> mBufferedInputBuses;                                                                  \
  std::vector<mplug::auv3::BufferedOutputBus> mBufferedOutputBuses;                                                                \
  AUAudioUnitBusArray* mInputBusArray;                                                                                             \
  AUAudioUnitBusArray* mOutputBusArray;                                                                                            \
  AUParameterTree* mParameterTree;                                                                                                 \
  AUMIDIOutputEventBlock mMidiOutputEventBlock;                                                                                    \
  NSArray<AUAudioUnitPreset*>* mPresets;                                                                                           \
  AUAudioUnitPreset* mCurrentPreset;                                                                                               \
}                                                                                                                                  \
                                                                                                                                   \
@synthesize parameterTree = mParameterTree;                                                                                        \
@synthesize factoryPresets = mPresets;                                                                                             \
                                                                                                                                   \
- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription                                      \
                                     options:(AudioComponentInstantiationOptions)options                                           \
                                       error:(NSError**)outError                                                                   \
{                                                                                                                                  \
  self = [super initWithComponentDescription:componentDescription options:options error:outError];                                 \
  if (self == nil) return nil;                                                                                                     \
                                                                                                                                   \
  mAdapter = std::make_unique<PluginAdapter>();                                                                                    \
                                                                                                                                   \
  [self setupAudioBuses];                                                                                                          \
  [self setupParameterTree];                                                                                                       \
  [self setupPresets];                                                                                                             \
                                                                                                                                   \
  return self;                                                                                                                     \
}                                                                                                                                  \
                                                                                                                                   \
- (void)dealloc                                                                                                                    \
{                                                                                                                                  \
  mAdapter.reset();                                                                                                                \
}                                                                                                                                  \
                                                                                                                                   \
- (void)setupAudioBuses                                                                                                            \
{                                                                                                                                  \
  const double defaultSampleRate = 44100.0;                                                                                        \
  const auto inputBusCount = PluginAdapter::inputBusCount();                                                                       \
  const auto outputBusCount = PluginAdapter::outputBusCount();                                                                     \
                                                                                                                                   \
  if (inputBusCount > 0)                                                                                                           \
  {                                                                                                                                \
    NSMutableArray* inputBuses = [[NSMutableArray alloc] init];                                                                    \
    mBufferedInputBuses.resize(inputBusCount);                                                                                     \
                                                                                                                                   \
    for (std::size_t i = 0; i < inputBusCount; ++i)                                                                                \
    {                                                                                                                              \
      const auto busInfo = PluginClass::inputBusInfo(i);                                                                           \
      const auto channelCount = static_cast<int>(busInfo.channelCount);                                                            \
      const auto layoutTag = MPlugLayoutTagForChannelCount(channelCount);                                                          \
      AVAudioChannelLayout* layout = [[AVAudioChannelLayout alloc] initWithLayoutTag:layoutTag];                                   \
      AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:defaultSampleRate channelLayout:layout];     \
      mBufferedInputBuses[i].allocate(format, 1024);                                                                               \
      [inputBuses addObject:mBufferedInputBuses[i].bus()];                                                                         \
    }                                                                                                                              \
    mInputBusArray = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeInput busses:inputBuses];       \
  }                                                                                                                                \
                                                                                                                                   \
  if (outputBusCount > 0)                                                                                                          \
  {                                                                                                                                \
    NSMutableArray* outputBuses = [[NSMutableArray alloc] init];                                                                   \
    mBufferedOutputBuses.resize(outputBusCount);                                                                                   \
                                                                                                                                   \
    for (std::size_t i = 0; i < outputBusCount; ++i)                                                                               \
    {                                                                                                                              \
      const auto busInfo = PluginClass::outputBusInfo(i);                                                                          \
      const auto channelCount = static_cast<int>(busInfo.channelCount);                                                            \
      const auto layoutTag = MPlugLayoutTagForChannelCount(channelCount);                                                          \
      AVAudioChannelLayout* layout = [[AVAudioChannelLayout alloc] initWithLayoutTag:layoutTag];                                   \
      AVAudioFormat* format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:defaultSampleRate channelLayout:layout];     \
      mBufferedOutputBuses[i].allocate(format, 1024);                                                                              \
      [outputBuses addObject:mBufferedOutputBuses[i].bus()];                                                                       \
    }                                                                                                                              \
    mOutputBusArray = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses:outputBuses];    \
  }                                                                                                                                \
}                                                                                                                                  \
                                                                                                                                   \
- (void)setupParameterTree                                                                                                         \
{                                                                                                                                  \
  NSMutableArray<AUParameter*>* params = [[NSMutableArray alloc] init];                                                            \
                                                                                                                                   \
  for (std::size_t i = 0; i < PluginClass::parameterCount(); ++i)                                                                  \
  {                                                                                                                                \
    const auto info = PluginClass::parameterInfo(i);                                                                               \
    AudioUnitParameterUnit unit = kAudioUnitParameterUnit_Generic;                                                                 \
    AudioUnitParameterOptions options = kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable;                   \
                                                                                                                                   \
    if (info.isAutomatable())                                                                                                      \
    {                                                                                                                              \
      options |= kAudioUnitParameterFlag_IsHighResolution;                                                                         \
    }                                                                                                                              \
                                                                                                                                   \
    switch (info.unit)                                                                                                             \
    {                                                                                                                              \
      case mplug::ParameterUnit::Decibels: unit = kAudioUnitParameterUnit_Decibels; break;                                         \
      case mplug::ParameterUnit::Percent: unit = kAudioUnitParameterUnit_Percent; break;                                           \
      case mplug::ParameterUnit::Hertz: unit = kAudioUnitParameterUnit_Hertz; break;                                               \
      case mplug::ParameterUnit::Seconds: unit = kAudioUnitParameterUnit_Seconds; break;                                           \
      case mplug::ParameterUnit::Milliseconds: unit = kAudioUnitParameterUnit_Milliseconds; break;                                 \
      case mplug::ParameterUnit::Samples: unit = kAudioUnitParameterUnit_SampleFrames; break;                                      \
      case mplug::ParameterUnit::Semitones: unit = kAudioUnitParameterUnit_RelativeSemiTones; break;                               \
      case mplug::ParameterUnit::Cents: unit = kAudioUnitParameterUnit_Cents; break;                                               \
      case mplug::ParameterUnit::Octaves: unit = kAudioUnitParameterUnit_Octaves; break;                                           \
      case mplug::ParameterUnit::Ratio: unit = kAudioUnitParameterUnit_Ratio; break;                                               \
      default: break;                                                                                                              \
    }                                                                                                                              \
                                                                                                                                   \
    AUParameter* param = [AUParameterTree createParameterWithIdentifier:[NSString stringWithFormat:@"param%zu", i]                 \
                                                                   name:[NSString stringWithUTF8String:std::string(info.name).c_str()]  \
                                                                address:static_cast<AUParameterAddress>(i)                         \
                                                                    min:static_cast<AUValue>(info.minValue)                        \
                                                                    max:static_cast<AUValue>(info.maxValue)                        \
                                                                   unit:unit                                                       \
                                                               unitName:nil                                                        \
                                                                  flags:options                                                    \
                                                           valueStrings:nil                                                        \
                                                    dependentParameters:nil];                                                      \
    param.value = static_cast<AUValue>(info.defaultValue);                                                                         \
    [params addObject:param];                                                                                                      \
  }                                                                                                                                \
                                                                                                                                   \
  mParameterTree = [AUParameterTree createTreeWithChildren:params];                                                                \
                                                                                                                                   \
  __block PluginAdapter* adapter = mAdapter.get();                                                                                 \
                                                                                                                                   \
  mParameterTree.implementorValueObserver = ^(AUParameter* param, AUValue value) {                                                 \
    adapter->setParameter(param.address, value);                                                                                   \
  };                                                                                                                               \
                                                                                                                                   \
  mParameterTree.implementorValueProvider = ^(AUParameter* param) {                                                                \
    return adapter->getParameter(param.address);                                                                                   \
  };                                                                                                                               \
                                                                                                                                   \
  mParameterTree.implementorStringFromValueCallback = ^(AUParameter* param, const AUValue* valuePtr) {                             \
    const AUValue value = valuePtr ? *valuePtr : param.value;                                                                      \
    /* The host draws the unit label from the AUParameter's unit, so omit it here. */                                              \
    const auto text = mplug::formatParameterValue(PluginClass::parameterInfo(static_cast<std::size_t>(param.address)), value,      \
                                                  mplug::UnitLabel::Omit);                                                         \
    return [NSString stringWithUTF8String:text.c_str()];                                                                           \
  };                                                                                                                               \
}                                                                                                                                  \
                                                                                                                                   \
- (void)setupPresets                                                                                                               \
{                                                                                                                                  \
  mPresets = @[MPlugNewAUPreset(0, @"Default")];                                                                                   \
  mCurrentPreset = mPresets[0];                                                                                                    \
}                                                                                                                                  \
                                                                                                                                   \
- (AUAudioUnitBusArray*)inputBusses { return mInputBusArray; }                                                                     \
- (AUAudioUnitBusArray*)outputBusses { return mOutputBusArray; }                                                                   \
                                                                                                                                   \
- (BOOL)allocateRenderResourcesAndReturnError:(NSError**)outError                                                                  \
{                                                                                                                                  \
  if (![super allocateRenderResourcesAndReturnError:outError]) return NO;                                                          \
                                                                                                                                   \
  const auto maxFrames = self.maximumFramesToRender;                                                                               \
  double sampleRate = 44100.0;                                                                                                     \
                                                                                                                                   \
  if (mBufferedOutputBuses.size() > 0)                                                                                             \
  {                                                                                                                                \
    sampleRate = mBufferedOutputBuses[0].bus().format.sampleRate;                                                                  \
  }                                                                                                                                \
  else if (mBufferedInputBuses.size() > 0)                                                                                         \
  {                                                                                                                                \
    sampleRate = mBufferedInputBuses[0].bus().format.sampleRate;                                                                   \
  }                                                                                                                                \
                                                                                                                                   \
  for (auto& bus : mBufferedInputBuses)                                                                                            \
  {                                                                                                                                \
    bus.allocate(bus.bus().format, maxFrames);                                                                                     \
  }                                                                                                                                \
  for (auto& bus : mBufferedOutputBuses)                                                                                           \
  {                                                                                                                                \
    bus.allocate(bus.bus().format, maxFrames);                                                                                     \
  }                                                                                                                                \
                                                                                                                                   \
  if (self.MIDIOutputEventBlock)                                                                                                   \
  {                                                                                                                                \
    mMidiOutputEventBlock = self.MIDIOutputEventBlock;                                                                             \
    mAdapter->setMidiOutputEventBlock(mMidiOutputEventBlock);                                                                      \
  }                                                                                                                                \
                                                                                                                                   \
  mAdapter->setHostTransportBlocks(self.musicalContextBlock, self.transportStateBlock);                                            \
                                                                                                                                   \
  mAdapter->prepare(sampleRate, maxFrames);                                                                                        \
                                                                                                                                   \
  return YES;                                                                                                                      \
}                                                                                                                                  \
                                                                                                                                   \
- (void)deallocateRenderResources                                                                                                  \
{                                                                                                                                  \
  for (auto& bus : mBufferedInputBuses) bus.deallocate();                                                                          \
  for (auto& bus : mBufferedOutputBuses) bus.deallocate();                                                                         \
  mAdapter->setMidiOutputEventBlock(nil);                                                                                          \
  mMidiOutputEventBlock = nil;                                                                                                     \
  mAdapter->setHostTransportBlocks(nil, nil);                                                                                      \
  mAdapter->reset();                                                                                                               \
  [super deallocateRenderResources];                                                                                               \
}                                                                                                                                  \
                                                                                                                                   \
- (AUInternalRenderBlock)internalRenderBlock                                                                                       \
{                                                                                                                                  \
  __block PluginAdapter* adapter = mAdapter.get();                                                                                 \
  __block std::vector<mplug::auv3::BufferedInputBus>* inputBuses = &mBufferedInputBuses;                                           \
  __block std::vector<mplug::auv3::BufferedOutputBus>* outputBuses = &mBufferedOutputBuses;                                        \
                                                                                                                                   \
  return ^AUAudioUnitStatus(AudioUnitRenderActionFlags* actionFlags,                                                               \
                            const AudioTimeStamp* timestamp,                                                                       \
                            AVAudioFrameCount frameCount,                                                                          \
                            NSInteger outputBusNumber,                                                                             \
                            AudioBufferList* outputData,                                                                           \
                            const AURenderEvent* realtimeEventListHead,                                                            \
                            AURenderPullInputBlock pullInputBlock)                                                                 \
  {                                                                                                                                \
    AudioUnitRenderActionFlags pullFlags = 0;                                                                                      \
    AUAudioUnitStatus err = noErr;                                                                                                 \
                                                                                                                                   \
    AudioBufferList* inputBufferList = nil;                                                                                        \
                                                                                                                                   \
    for (std::size_t busIdx = 0; busIdx < inputBuses->size(); ++busIdx)                                                            \
    {                                                                                                                              \
      err = (*inputBuses)[busIdx].pullInput(&pullFlags, timestamp, frameCount, busIdx, pullInputBlock);                            \
      if (err != noErr) return err;                                                                                                \
      if (busIdx == 0) inputBufferList = (*inputBuses)[0].mutableAudioBufferList();                                                \
    }                                                                                                                              \
                                                                                                                                   \
    if (static_cast<std::size_t>(outputBusNumber) < outputBuses->size())                                                           \
    {                                                                                                                              \
      (*outputBuses)[outputBusNumber].prepareOutputBufferList(outputData, frameCount, true);                                       \
    }                                                                                                                              \
                                                                                                                                   \
    adapter->processWithEvents(timestamp, frameCount, realtimeEventListHead, inputBufferList, outputData);                         \
                                                                                                                                   \
    return noErr;                                                                                                                  \
  };                                                                                                                               \
}                                                                                                                                  \
                                                                                                                                   \
- (AUAudioUnitPreset*)currentPreset { return mCurrentPreset; }                                                                     \
                                                                                                                                   \
- (void)setCurrentPreset:(AUAudioUnitPreset*)currentPreset                                                                         \
{                                                                                                                                  \
  if (currentPreset == nil) return;                                                                                                \
  mCurrentPreset = currentPreset;                                                                                                  \
}                                                                                                                                  \
                                                                                                                                   \
- (BOOL)canProcessInPlace { return NO; }                                                                                           \
                                                                                                                                   \
- (NSTimeInterval)latency                                                                                                          \
{                                                                                                                                  \
  if constexpr (mplug::latency<PluginClass>() > 0)                                                                                \
  {                                                                                                                                \
    const double sr = mAdapter ? mAdapter->sampleRate() : 44100.0;                                                                 \
    return static_cast<double>(mplug::latency<PluginClass>()) / sr;                                                                \
  }                                                                                                                                \
  return 0.0;                                                                                                                      \
}                                                                                                                                  \
                                                                                                                                   \
- (NSTimeInterval)tailTime                                                                                                         \
{                                                                                                                                  \
  return mAdapter ? mAdapter->tailSeconds() : 0.0;                                                                                 \
}                                                                                                                                  \
                                                                                                                                   \
- (NSDictionary<NSString*, id>*)fullState                                                                                          \
{                                                                                                                                  \
  NSMutableDictionary* state = [[NSMutableDictionary alloc] init];                                                                 \
  NSData* pluginState = mAdapter->serializeState();                                                                                \
  [state setObject:pluginState forKey:@"mplug_state"];                                                                             \
  return state;                                                                                                                    \
}                                                                                                                                  \
                                                                                                                                   \
- (void)setFullState:(NSDictionary<NSString*, id>*)fullState                                                                       \
{                                                                                                                                  \
  NSData* pluginState = [fullState objectForKey:@"mplug_state"];                                                                   \
  if (pluginState) mAdapter->deserializeState(pluginState);                                                                        \
}                                                                                                                                  \
                                                                                                                                   \
- (NSArray<NSString*>*)MIDIOutputNames                                                                                             \
{                                                                                                                                  \
  if constexpr (mplug::generatesMidi<PluginClass>())                                                                               \
  {                                                                                                                                \
    return @[@"MIDI Out"];                                                                                                         \
  }                                                                                                                                \
  return @[];                                                                                                                      \
}                                                                                                                                  \
                                                                                                                                   \
- (BOOL)sendMidiData:(int64_t)sampleTime length:(NSInteger)length bytes:(const uint8_t*)midiBytes                                  \
{                                                                                                                                  \
  if (mMidiOutputEventBlock)                                                                                                       \
  {                                                                                                                                \
    OSStatus status = mMidiOutputEventBlock(sampleTime, 0, length, midiBytes);                                                     \
    return status == noErr;                                                                                                        \
  }                                                                                                                                \
  return NO;                                                                                                                       \
}                                                                                                                                  \
                                                                                                                                   \
@end                                                                                                                               \
                                                                                                                                   \
@interface ViewControllerClassName : MPlugAUViewControllerBase <AUAudioUnitFactory>                                                \
@property (nonatomic, strong) AUAudioUnit* audioUnit;                                                                              \
@end                                                                                                                               \
                                                                                                                                   \
@implementation ViewControllerClassName                                                                                            \
                                                                                                                                   \
@synthesize audioUnit = _audioUnit;                                                                                                \
                                                                                                                                   \
- (AUAudioUnit*)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc error:(NSError**)error                     \
{                                                                                                                                  \
  _audioUnit = [[AudioUnitClassName alloc] initWithComponentDescription:desc options:0 error:error];                               \
  return _audioUnit;                                                                                                               \
}                                                                                                                                  \
                                                                                                                                   \
@end
