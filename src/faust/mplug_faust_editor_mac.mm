// MPlug Faust Editor - macOS implementation
// Helper functions for WebView embedding on macOS

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>

// Callback type for editor destruction notification
typedef void (*MPlugEditorDestroyCallback)(void* context);

// Helper view for AUv2 that notifies when the host removes it
// This is necessary because AUv2 hosts manage the view lifecycle differently from VST3/CLAP
@interface MPlugWebViewHelper : NSView
{
  NSView* mWebView;
  MPlugEditorDestroyCallback mDestroyCallback;
  void* mCallbackContext;
}
- (instancetype)initWithWebView:(NSView*)webView
                          width:(int)width
                         height:(int)height
                destroyCallback:(MPlugEditorDestroyCallback)callback
                        context:(void*)context;
@end

@implementation MPlugWebViewHelper

- (instancetype)initWithWebView:(NSView*)webView
                          width:(int)width
                         height:(int)height
                destroyCallback:(MPlugEditorDestroyCallback)callback
                        context:(void*)context
{
  self = [super initWithFrame:NSMakeRect(0, 0, width, height)];
  if (self)
  {
    mWebView = webView;
    mDestroyCallback = callback;
    mCallbackContext = context;

    // Set WebView frame and add as subview
    [mWebView setFrame:NSMakeRect(0, 0, width, height)];
    [self addSubview:mWebView];
  }
  return self;
}

- (void)removeFromSuperview
{
  // For AUv2, this is called when the host closes the editor window
  // Notify the plugin so it can clean up
  if (mDestroyCallback && mCallbackContext)
  {
    mDestroyCallback(mCallbackContext);
    mDestroyCallback = nullptr;
    mCallbackContext = nullptr;
  }
  [super removeFromSuperview];
}

- (void)setFrameSize:(NSSize)newSize
{
  [super setFrameSize:newSize];
  if (mWebView)
  {
    [mWebView setFrame:NSMakeRect(0, 0, newSize.width, newSize.height)];
  }
}

- (BOOL)isFlipped
{
  return YES;
}

@end

namespace mplug::faust
{

void addWebViewToParent(void* webViewHandle, void* parentViewHandle, int width, int height)
{
  if (!webViewHandle || !parentViewHandle)
    return;

  NSView* webView = (__bridge NSView*)webViewHandle;
  NSView* parent = (__bridge NSView*)parentViewHandle;

  // Set frame to match requested size
  [webView setFrame:NSMakeRect(0, 0, width, height)];

  // Add as subview
  [parent addSubview:webView];
}

void removeWebViewFromParent(void* webViewHandle)
{
  if (!webViewHandle)
    return;

  NSView* webView = (__bridge NSView*)webViewHandle;
  [webView removeFromSuperview];
}

void resizeWebView(void* webViewHandle, int width, int height)
{
  if (!webViewHandle)
    return;

  NSView* webView = (__bridge NSView*)webViewHandle;
  [webView setFrame:NSMakeRect(0, 0, width, height)];
}

// Create a helper view for AUv2 that contains the WebView
// The helper view notifies via callback when it's removed from the view hierarchy
void* createWebViewHelper(void* webViewHandle, int width, int height,
                          void (*destroyCallback)(void*), void* callbackContext)
{
  if (!webViewHandle)
    return nullptr;

  NSView* webView = (__bridge NSView*)webViewHandle;
  MPlugWebViewHelper* helper = [[MPlugWebViewHelper alloc]
    initWithWebView:webView
              width:width
             height:height
    destroyCallback:destroyCallback
            context:callbackContext];

  return (__bridge_retained void*)helper;
}

// Release the helper view (call when done with it, not via removeFromSuperview)
void releaseWebViewHelper(void* helperHandle)
{
  if (!helperHandle)
    return;

  MPlugWebViewHelper* helper = (__bridge_transfer MPlugWebViewHelper*)helperHandle;
  (void)helper; // Release happens automatically with ARC transfer
}

} // namespace mplug::faust

#endif // __APPLE__
