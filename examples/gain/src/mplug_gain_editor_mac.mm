#include "mplug_gain.h"

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>

// Simple test view that displays "Editor works!"
@interface MPlugGainEditorView : NSView
@end

@implementation MPlugGainEditorView

- (instancetype)initWithFrame:(NSRect)frame
{
  self = [super initWithFrame:frame];
  if (self)
  {
    self.wantsLayer = YES;
    self.layer.backgroundColor = [[NSColor colorWithCalibratedRed:0.2 green:0.2 blue:0.25 alpha:1.0] CGColor];

    // Create label
    NSTextField* label = [[NSTextField alloc] initWithFrame:NSMakeRect(0, frame.size.height / 2 - 20, frame.size.width, 40)];
    label.stringValue = @"MPlug Gain - Editor works!";
    label.font = [NSFont systemFontOfSize:24 weight:NSFontWeightMedium];
    label.textColor = [NSColor whiteColor];
    label.backgroundColor = [NSColor clearColor];
    label.bordered = NO;
    label.editable = NO;
    label.selectable = NO;
    label.alignment = NSTextAlignmentCenter;
    label.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin | NSViewMaxYMargin;

    [self addSubview:label];
  }
  return self;
}

- (BOOL)isFlipped
{
  return YES;
}

@end

void* MPlugGain::createEditor(void* parentView, mplug::WindowType windowType)
{
  if (windowType != mplug::WindowType::Cocoa)
  {
    return nullptr;
  }

  NSView* parent = (__bridge NSView*)parentView;
  NSRect frame = NSMakeRect(0, 0, 400, 300);

  MPlugGainEditorView* editorView = [[MPlugGainEditorView alloc] initWithFrame:frame];
  [parent addSubview:editorView];

  mEditorView = (void*)editorView;
  return mEditorView;
}

void MPlugGain::destroyEditor()
{
  if (mEditorView)
  {
    NSView* view = (NSView*)mEditorView;
    [view removeFromSuperview];
    [view release];
    mEditorView = nullptr;
  }
}

#else

// Stub implementations for non-macOS platforms
void* MPlugGain::createEditor(void*, mplug::WindowType)
{
  return nullptr;
}

void MPlugGain::destroyEditor()
{
  mEditorView = nullptr;
}

#endif
