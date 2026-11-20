#include "wclap_host.h"
#include "wclap_host_editor_html.h"

#if defined(__APPLE__)

#import <Cocoa/Cocoa.h>

#include <choc/gui/choc_WebView.h>
#include <choc/containers/choc_Value.h>

#include <memory>
#include <string>

// Editor implementation using CHOC WebView
// The webview is stored per-instance to allow multiple plugin instances
struct MPlugWClapHostEditor
{
  std::unique_ptr<choc::ui::WebView> webView;
  MPlugWClapHost* plugin = nullptr;
};

// Use a simple storage mechanism for the editor
static thread_local MPlugWClapHostEditor* sCurrentEditor = nullptr;

void* MPlugWClapHost::createEditor(void* parentView, mplug::WindowType windowType)
{
  if (windowType != mplug::WindowType::Cocoa)
  {
    return nullptr;
  }

  @autoreleasepool
  {
    NSView* parent = (__bridge NSView*)parentView;

    // Create editor storage
    auto* editor = new MPlugWClapHostEditor();
    editor->plugin = this;

    // Create WebView
    choc::ui::WebView::Options opts;
    opts.enableDebugMode = false;

    editor->webView = std::make_unique<choc::ui::WebView>(opts);

    // Bind JavaScript functions

    // Open native file picker and load the selected WCLAP
    editor->webView->bind("openAndLoadWclap", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      @autoreleasepool
      {
        NSOpenPanel* panel = [NSOpenPanel openPanel];
        [panel setCanChooseFiles:YES];
        [panel setCanChooseDirectories:YES];  // .wclap is a directory bundle
        [panel setAllowsMultipleSelection:NO];
        [panel setMessage:@"Select a WCLAP plugin"];

        // Can't filter by .wclap extension easily since it's a directory
        // User needs to select the .wclap folder

        auto result = choc::value::createObject("result");

        if ([panel runModal] == NSModalResponseOK)
        {
          NSURL* url = [[panel URLs] firstObject];
          if (url)
          {
            NSString* path = [url path];
            std::string pathStr([path UTF8String]);

            bool success = setWclapPath(pathStr);
            result.addMember("success", success);
            if (success)
            {
              result.addMember("name", getHostedPluginName());
              result.addMember("path", getWclapPath());
            }
            return result;
          }
        }

        result.addMember("success", false);
        return result;
      }
    });

    // Load from a known path (for programmatic use)
    editor->webView->bind("loadWclapFile", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() > 0)
      {
        std::string path(args[0].getString());
        bool success = setWclapPath(path);

        auto result = choc::value::createObject("result");
        result.addMember("success", success);
        if (success)
        {
          result.addMember("name", getHostedPluginName());
          result.addMember("path", getWclapPath());
        }
        return result;
      }
      auto result = choc::value::createObject("result");
      result.addMember("success", false);
      return result;
    });

    editor->webView->bind("getCurrentPath", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      return choc::value::createString(getWclapPath());
    });

    editor->webView->bind("getPluginName", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      return choc::value::createString(getHostedPluginName());
    });

    editor->webView->bind("setMix", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() > 0)
      {
        setParameterValue(0, args[0].getFloat64());
      }
      return {};
    });

    editor->webView->bind("getMix", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      return choc::value::createFloat64(getParameterValue(0));
    });

    // Generate and set HTML content
    std::string html = wclap_host::generateEditorHTML(getWclapPath(), getHostedPluginName(), getParameterValue(0));
    editor->webView->setHTML(html);

    // Get native view handle
    void* webViewHandle = editor->webView->getViewHandle();
    NSView* webViewNSView = (__bridge NSView*)webViewHandle;

    // Set frame to match default editor size
    webViewNSView.frame = NSMakeRect(0, 0, 500, 300);
    webViewNSView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    // Add to parent if provided (plugin formats provide parent, app format may not)
    if (parent)
    {
      [parent addSubview:webViewNSView];
    }

    // Store editor struct for cleanup, but return the actual NSView handle
    mEditorView = editor;
    return webViewHandle;
  }
}

void MPlugWClapHost::destroyEditor()
{
  if (mEditorView)
  {
    @autoreleasepool
    {
      auto* editor = static_cast<MPlugWClapHostEditor*>(mEditorView);

      if (editor->webView)
      {
        void* webViewHandle = editor->webView->getViewHandle();
        NSView* webViewNSView = (__bridge NSView*)webViewHandle;
        [webViewNSView removeFromSuperview];
      }

      delete editor;
      mEditorView = nullptr;
    }
  }
}

#else

// Stub implementations for non-macOS platforms
void* MPlugWClapHost::createEditor(void*, mplug::WindowType)
{
  return nullptr;
}

void MPlugWClapHost::destroyEditor()
{
  mEditorView = nullptr;
}

#endif
