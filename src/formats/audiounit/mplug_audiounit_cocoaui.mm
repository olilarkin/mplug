// MPlug AudioUnit Cocoa UI Factory
// Provides NSView-based UI for AudioUnit v2 plugins

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <AudioUnit/AudioUnit.h>
#import <AudioUnit/AUCocoaUIView.h>

#include "mplug_audiounit_editor.h"

// Factory class that creates views for AudioUnits
// The class name "MPlugAUCocoaViewFactory" must match what's returned by kAudioUnitProperty_CocoaUI
@interface MPlugAUCocoaViewFactory : NSObject <AUCocoaUIBase>
@end

@implementation MPlugAUCocoaViewFactory

- (unsigned)interfaceVersion
{
  return 0;
}

- (NSString*)description
{
  return @"MPlug AudioUnit View Factory";
}

- (NSView*)uiViewForAudioUnit:(AudioUnit)inAU withSize:(NSSize)inPreferredSize
{
  (void)inPreferredSize;

  // Get the editor host from the AudioUnit via custom property
  void* hostPtr = nullptr;
  UInt32 propertySize = sizeof(hostPtr);

  OSStatus result = AudioUnitGetProperty(
    inAU,
    mplug::au::kMPlugEditorHostPropertyID,
    kAudioUnitScope_Global,
    0,
    &hostPtr,
    &propertySize
  );

  if (result != noErr || !hostPtr)
  {
    return nil;
  }

  auto* host = static_cast<mplug::au::MPlugAUEditorHost*>(hostPtr);

  if (!host->hasEditor())
  {
    return nil;
  }

  // Pass nullptr as parent - following iPlug2 pattern for AUv2
  // The plugin creates a standalone helper view that contains the WebView
  // The host will add this view to its window hierarchy
  void* viewHandle = host->createEditor(nullptr);

  if (!viewHandle)
  {
    return nil;
  }

  // Return the plugin's view directly to the host
  // The view is owned by the plugin and will be cleaned up when removeFromSuperview is called
  return (__bridge NSView*)viewHandle;
}

@end

#endif // __APPLE__
