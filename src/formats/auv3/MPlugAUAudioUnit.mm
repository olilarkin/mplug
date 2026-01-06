#import "MPlugAUAudioUnit.h"

#if !__has_feature(objc_arc)
#error This file must be compiled with ARC. Use -fobjc-arc flag
#endif

@implementation MPlugAUAudioUnitBase

- (BOOL)sendMidiData:(int64_t)sampleTime length:(NSInteger)length bytes:(const uint8_t*)midiBytes
{
  // Subclass implements via MPLUG_AUV3 macro
  return NO;
}

@end
