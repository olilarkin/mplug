// MPlug AudioUnit Cocoa UI Factory
// Provides NSView-based UI for AudioUnit v2 plugins

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <AudioUnit/AudioUnit.h>
#import <AudioUnit/AUCocoaUIView.h>

#include "mplug_audiounit_editor.h"

#include <memory>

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

// Container that hosts the plugin's WebView. It has two jobs:
//
// 1. Resizing (resizable editors only): AUv2 negotiates editor size through the
//    returned NSView's frame; by sizing the content to our bounds and calling
//    back into the plugin on every frame change we keep the WebView filling the
//    window and let the plugin (and its JS) learn the new size.
//
// 2. Editor teardown on window close (all editors): AUv2 has no "UI closed"
//    callback — the host just releases its last reference to the view. dealloc
//    is therefore the only close signal, and it must call destroyEditor, or the
//    editor (WebView, poll timers) keeps running invisibly. Worse, a reopen
//    then creates a second editor while the first still polls, and once the AU
//    is disposed the orphaned timer fires into freed plugin memory — a
//    use-after-free crash (seen in REAPER). The host may equally release the
//    view AFTER disposing the AU, so the callback is guarded by mHostAlive,
//    which the adapter's destructor flips to false.
@interface MPLUG_AU_CONTAINER_CLASS : NSView
{
@public
  mplug::au::MPlugAUEditorHost* mHost;   // not owned; only valid while *mHostAlive
  std::shared_ptr<const bool> mHostAlive;
  NSView* mContentView;                  // the plugin's WebView (held as subview)
  BOOL mResizable;
}
@end

@implementation MPLUG_AU_CONTAINER_CLASS

- (void)setFrameSize:(NSSize)newSize
{
  [super setFrameSize:newSize];
  if (!mResizable)
    return;
  if (mContentView)
    [mContentView setFrame:NSMakeRect(0, 0, newSize.width, newSize.height)];
  if (mHost && mHostAlive && *mHostAlive)
    mHost->onEditorResize(static_cast<int>(newSize.width), static_cast<int>(newSize.height));
}

- (void)dealloc
{
  // Identity-checked: the adapter destroys the editor only if this view's
  // content is still the current editor, so a host that opens a replacement
  // view before releasing the old one (REAPER) can't have the stale release
  // kill the new editor. The alive flag guards against the host releasing the
  // view after the AU itself was disposed.
  if (mHost && mHostAlive && *mHostAlive && mContentView)
    mHost->onCocoaViewReleased((__bridge void*)mContentView);
  mHost = nullptr;
  mContentView = nil;
#if !__has_feature(objc_arc)
  [super dealloc];
#endif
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

  // Wrap the WebView in the container for EVERY editor — resizable or not —
  // because the container's dealloc is the only place editor teardown on
  // window close can be hooked (see the container comment above). The
  // container becomes the AU view the host owns; the WebView remains owned by
  // the plugin (its NSView is released when the plugin's destroyEditor runs).
  const NSRect frame = NSMakeRect(0, 0, host->getDefaultEditorWidth(), host->getDefaultEditorHeight());
  MPLUG_AU_CONTAINER_CLASS* container = [[MPLUG_AU_CONTAINER_CLASS alloc] initWithFrame:frame];
  container->mHost = host;
  container->mHostAlive = host->hostAliveFlag();
  container->mContentView = contentView;
  container->mResizable = host->editorResizable() ? YES : NO;
  [container setAutoresizesSubviews:NO];  // we resize the content explicitly
  [contentView setFrame:frame];
  [contentView setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
  [container addSubview:contentView];
  return container;
}

@end

#endif // __APPLE__
