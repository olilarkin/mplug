// MPlug AudioUnit Cocoa UI Factory
// Provides NSView-based UI for AudioUnit v2 plugins

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <AudioUnit/AudioUnit.h>
#import <AudioUnit/AUCocoaUIView.h>

#include "mplug_audiounit_editor.h"

// MPLUG_AU_VIEW_CLASS must be defined uniquely per plugin to avoid Objective-C runtime collisions
// It should match what's returned by kAudioUnitProperty_CocoaUI
#ifndef MPLUG_AU_VIEW_CLASS
  #error "MPLUG_AU_VIEW_CLASS must be defined (e.g., -DMPLUG_AU_VIEW_CLASS=MyPluginViewFactory)"
#endif

// Helper macros to stringify the class name
#define MPLUG_STRINGIFY2(x) #x
#define MPLUG_STRINGIFY(x) MPLUG_STRINGIFY2(x)

// Derive a unique container-view class name from the (already unique) factory
// class name, so multiple MPlug AUs in one process don't collide at runtime.
#define MPLUG_CONCAT2(a, b) a##b
#define MPLUG_CONCAT(a, b) MPLUG_CONCAT2(a, b)
#define MPLUG_AU_CONTAINER_CLASS MPLUG_CONCAT(MPLUG_AU_VIEW_CLASS, Container)

// Container that hosts the plugin's WebView and forwards host-driven resizes.
// AUv2 negotiates editor size through the returned NSView's frame; by sizing the
// content to our bounds and calling back into the plugin on every frame change we
// keep the WebView filling the window and let the plugin (and its JS) learn the
// new size.
@interface MPLUG_AU_CONTAINER_CLASS : NSView
{
@public
  mplug::au::MPlugAUEditorHost* mHost;  // not owned
  NSView* mContentView;                 // the plugin's WebView (held as subview)
}
@end

@implementation MPLUG_AU_CONTAINER_CLASS

- (void)setFrameSize:(NSSize)newSize
{
  [super setFrameSize:newSize];
  if (mContentView)
    [mContentView setFrame:NSMakeRect(0, 0, newSize.width, newSize.height)];
  if (mHost)
    mHost->onEditorResize(static_cast<int>(newSize.width), static_cast<int>(newSize.height));
}

@end

@interface MPLUG_AU_VIEW_CLASS : NSObject <AUCocoaUIBase>
@end

@implementation MPLUG_AU_VIEW_CLASS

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

  NSView* contentView = (__bridge NSView*)viewHandle;

  // For non-resizable editors, hand the WebView straight to the host as before.
  if (!host->editorResizable())
  {
    return contentView;
  }

  // For resizable editors, wrap the WebView in a container that resizes the
  // content to its bounds and forwards host-driven resizes to the plugin. The
  // container becomes the AU view the host owns; the WebView remains owned by the
  // plugin (its NSView is released when the plugin's destroyEditor runs).
  const NSRect frame = NSMakeRect(0, 0, host->getDefaultEditorWidth(), host->getDefaultEditorHeight());
  MPLUG_AU_CONTAINER_CLASS* container = [[MPLUG_AU_CONTAINER_CLASS alloc] initWithFrame:frame];
  container->mHost = host;
  container->mContentView = contentView;
  [container setAutoresizesSubviews:NO];  // we resize the content explicitly
  [contentView setFrame:frame];
  [contentView setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
  [container addSubview:contentView];
  return container;
}

@end

#endif // __APPLE__
