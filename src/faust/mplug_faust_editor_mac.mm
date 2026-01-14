// MPlug Faust Editor - macOS implementation
// Helper functions for WebView embedding on macOS

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>
#import <objc/message.h>

// Callback type for editor destruction notification
typedef void (*MPlugEditorDestroyCallback)(void* context);

// Dynamic class registration to avoid Objective-C class name collisions
// when multiple Faust plugins are loaded in the same process.
// Each plugin binary gets its own uniquely-named class at runtime.
namespace
{

// Ivars stored at fixed offsets in instances of our dynamic class
struct WebViewHelperIvars
{
  NSView* webView;
  MPlugEditorDestroyCallback destroyCallback;
  void* callbackContext;
};

WebViewHelperIvars* getIvars(id self)
{
  return reinterpret_cast<WebViewHelperIvars*>(
    reinterpret_cast<char*>((__bridge void*)self) + class_getInstanceSize([NSView class]));
}

// Method implementations for the dynamic class
id helperInitWithWebView(id self, SEL _cmd, NSView* webView, int width, int height,
                         MPlugEditorDestroyCallback callback, void* context)
{
  struct objc_super superInfo = {self, [NSView class]};
  using InitFrameFn = id (*)(struct objc_super*, SEL, NSRect);
  self = ((InitFrameFn)objc_msgSendSuper)(&superInfo, @selector(initWithFrame:),
                                          NSMakeRect(0, 0, width, height));

  if (self)
  {
    auto* ivars = getIvars(self);
    ivars->webView = webView;
    ivars->destroyCallback = callback;
    ivars->callbackContext = context;

    [webView setFrame:NSMakeRect(0, 0, width, height)];
    [self addSubview:webView];
  }
  return self;
}

void helperRemoveFromSuperview(id self, SEL _cmd)
{
  auto* ivars = getIvars(self);
  if (ivars->destroyCallback && ivars->callbackContext)
  {
    ivars->destroyCallback(ivars->callbackContext);
    ivars->destroyCallback = nullptr;
    ivars->callbackContext = nullptr;
  }

  struct objc_super superInfo = {self, [NSView class]};
  using VoidSuperFn = void (*)(struct objc_super*, SEL);
  ((VoidSuperFn)objc_msgSendSuper)(&superInfo, @selector(removeFromSuperview));
}

void helperSetFrameSize(id self, SEL _cmd, NSSize newSize)
{
  struct objc_super superInfo = {self, [NSView class]};
  using SetFrameSizeFn = void (*)(struct objc_super*, SEL, NSSize);
  ((SetFrameSizeFn)objc_msgSendSuper)(&superInfo, @selector(setFrameSize:), newSize);

  auto* ivars = getIvars(self);
  if (ivars->webView)
  {
    [ivars->webView setFrame:NSMakeRect(0, 0, newSize.width, newSize.height)];
  }
}

BOOL helperIsFlipped(id self, SEL _cmd)
{
  return YES;
}

Class gWebViewHelperClass = nil;

Class getWebViewHelperClass()
{
  static dispatch_once_t onceToken;
  dispatch_once(&onceToken, ^{
    // Generate a unique class name using this binary's address
    char className[64];
    snprintf(className, sizeof(className), "MPlugWebViewHelper_%p", (void*)&gWebViewHelperClass);

    gWebViewHelperClass = objc_allocateClassPair([NSView class], className, sizeof(WebViewHelperIvars));
    if (gWebViewHelperClass)
    {
      // Add methods
      class_addMethod(gWebViewHelperClass,
                      @selector(initWithWebView:width:height:destroyCallback:context:),
                      (IMP)helperInitWithWebView, "@@:@ii^v^v");
      class_addMethod(gWebViewHelperClass,
                      @selector(removeFromSuperview),
                      (IMP)helperRemoveFromSuperview, "v@:");
      class_addMethod(gWebViewHelperClass,
                      @selector(setFrameSize:),
                      (IMP)helperSetFrameSize, "v@:{NSSize=dd}");
      class_addMethod(gWebViewHelperClass,
                      @selector(isFlipped),
                      (IMP)helperIsFlipped, "c@:");

      objc_registerClassPair(gWebViewHelperClass);
    }
  });
  return gWebViewHelperClass;
}

} // anonymous namespace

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
  Class helperClass = getWebViewHelperClass();
  if (!helperClass)
    return nullptr;

  id helper = [helperClass alloc];
  using InitFn = id (*)(id, SEL, NSView*, int, int, MPlugEditorDestroyCallback, void*);
  helper = ((InitFn)objc_msgSend)(helper,
                                  @selector(initWithWebView:width:height:destroyCallback:context:),
                                  webView, width, height, destroyCallback, callbackContext);

  return (void*)[helper retain];
}

// Release the helper view (call when done with it, not via removeFromSuperview)
void releaseWebViewHelper(void* helperHandle)
{
  if (!helperHandle)
    return;

  id helper = (id)helperHandle;
  [helper release];
}

} // namespace mplug::faust

#endif // __APPLE__
