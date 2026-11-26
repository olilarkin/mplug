// Windows editor implementation for MPlugWClapHost

#include "wclap_host.h"
#include "wclap_host_editor_html.h"

#if defined(_WIN32)

  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>

  #include <shobjidl.h>

  #include <choc/containers/choc_Value.h>
  #include <choc/gui/choc_WebView.h>

  #include <memory>
  #include <string>

namespace
{

std::string toUtf8(const wchar_t* wide)
{
  if (!wide || !*wide)
  {
    return {};
  }

  const int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
  if (length <= 1)
  {
    return {};
  }

  // length includes the terminating null, which is dropped again below
  std::string utf8(static_cast<std::size_t>(length), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8.data(), length, nullptr, nullptr);
  utf8.resize(static_cast<std::size_t>(length - 1));
  return utf8;
}

// Shows a folder picker, because a .wclap plugin is a directory bundle.
// Returns the chosen path, or an empty string if the dialog was cancelled.
std::string chooseWclapBundle(HWND owner)
{
  std::string path;

  const HRESULT initialised = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  IFileOpenDialog* dialog = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
  {
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dialog->SetTitle(L"Select a WCLAP plugin");

    if (SUCCEEDED(dialog->Show(owner)))
    {
      IShellItem* item = nullptr;
      if (SUCCEEDED(dialog->GetResult(&item)))
      {
        PWSTR widePath = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &widePath)))
        {
          path = toUtf8(widePath);
          CoTaskMemFree(widePath);
        }
        item->Release();
      }
    }

    dialog->Release();
  }

  if (SUCCEEDED(initialised))
  {
    CoUninitialize();
  }

  return path;
}

// Editor implementation using CHOC WebView
// The webview is stored per-instance to allow multiple plugin instances
struct MPlugWClapHostEditor
{
  std::unique_ptr<choc::ui::WebView> webView;
};

choc::value::Value makeLoadResult(MPlugWClapHost& plugin, bool success)
{
  auto result = choc::value::createObject("result");
  result.addMember("success", success);
  if (success)
  {
    result.addMember("name", plugin.getHostedPluginName());
    result.addMember("path", plugin.getWclapPath());
  }
  return result;
}

} // namespace

void* MPlugWClapHost::createEditor(void* parentView, mplug::WindowType windowType)
{
  if (windowType != mplug::WindowType::Win32)
  {
    return nullptr;
  }

  HWND parent = static_cast<HWND>(parentView);

  auto editor = std::make_unique<MPlugWClapHostEditor>();

  choc::ui::WebView::Options options;
  options.enableDebugMode = false;

  // On Windows a WebView is not usable until it reports that it is ready, which happens
  // later on the message thread, so the functions and page are set up from this callback.
  options.webviewIsReady = [this](choc::ui::WebView& webView) {
    // Open native folder picker and load the selected WCLAP
    webView.bind("openAndLoadWclap", [this, &webView](const choc::value::ValueView&) -> choc::value::Value {
      const std::string path = chooseWclapBundle(GetAncestor(static_cast<HWND>(webView.getViewHandle()), GA_ROOT));
      if (path.empty())
      {
        return makeLoadResult(*this, false);
      }

      return makeLoadResult(*this, setWclapPath(path));
    });

    // Load from a known path (for programmatic use)
    webView.bind("loadWclapFile", [this](const choc::value::ValueView& args) -> choc::value::Value {
      if (args.isArray() && args.size() > 0)
      {
        return makeLoadResult(*this, setWclapPath(std::string(args[0].getString())));
      }

      return makeLoadResult(*this, false);
    });

    webView.bind("getCurrentPath", [this](const choc::value::ValueView&) -> choc::value::Value { return choc::value::createString(getWclapPath()); });

    webView.bind("getPluginName", [this](const choc::value::ValueView&) -> choc::value::Value { return choc::value::createString(getHostedPluginName()); });

    webView.bind("setMix", [this](const choc::value::ValueView& args) -> choc::value::Value {
      if (args.isArray() && args.size() > 0)
      {
        setParameterValue(0, args[0].getFloat64());
      }
      return {};
    });

    webView.bind("getMix", [this](const choc::value::ValueView&) -> choc::value::Value { return choc::value::createFloat64(getParameterValue(0)); });

    // Generate and set HTML content
    webView.setHTML(wclap_host::generateEditorHTML(getWclapPath(), getHostedPluginName(), getParameterValue(0)));
  };

  editor->webView = std::make_unique<choc::ui::WebView>(options);
  if (!editor->webView->loadedOK())
  {
    return nullptr;
  }

  void* webViewHandle = editor->webView->getViewHandle();

  // Add to parent if provided (plugin formats provide parent, app format may not)
  if (parent)
  {
    editor->webView->setParentWindow(parent);

    // Hosts size the parent in physical pixels, so fill it when it already has a size
    RECT parentRect{};
    const auto defaultSize = defaultEditorSize();
    int width = defaultSize.width;
    int height = defaultSize.height;
    if (GetClientRect(parent, &parentRect) && parentRect.right > 0 && parentRect.bottom > 0)
    {
      width = parentRect.right;
      height = parentRect.bottom;
    }
    SetWindowPos(static_cast<HWND>(webViewHandle), nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
  }

  // Store editor struct for cleanup, but return the actual HWND
  mEditorView = editor.release();
  return webViewHandle;
}

void MPlugWClapHost::destroyEditor()
{
  if (mEditorView)
  {
    // Destroying the WebView destroys its window, which removes it from the parent
    delete static_cast<MPlugWClapHostEditor*>(mEditorView);
    mEditorView = nullptr;
  }
}

#endif // _WIN32
