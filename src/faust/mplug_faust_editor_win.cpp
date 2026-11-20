// MPlug Faust Editor - Windows implementation
// Helper functions for WebView embedding on Windows

#if defined(_WIN32)

  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>

namespace mplug::faust
{

namespace
{

// Hosts size the parent window in physical pixels, so fill it when it has a size
// and only fall back to the requested size when it does not.
void fitToParent(HWND webView, HWND parent, int width, int height)
{
  RECT parentRect{};
  if (GetClientRect(parent, &parentRect) && parentRect.right > 0 && parentRect.bottom > 0)
  {
    width = parentRect.right;
    height = parentRect.bottom;
  }

  SetWindowPos(webView, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

} // namespace

void addWebViewToParent(void* webViewHandle, void* parentViewHandle, int width, int height)
{
  if (!webViewHandle || !parentViewHandle)
    return;

  HWND webView = static_cast<HWND>(webViewHandle);
  HWND parent = static_cast<HWND>(parentViewHandle);

  // The WebView's window is created as a hidden popup. Make it a child before parenting it;
  // WS_VISIBLE is left out so that ShowWindow below sends the WM_SHOWWINDOW the WebView relies on.
  SetWindowLongPtrW(webView, GWL_STYLE, WS_CHILD);
  SetParent(webView, parent);
  fitToParent(webView, parent, width, height);
  ShowWindow(webView, SW_SHOW);
}

void removeWebViewFromParent(void* webViewHandle)
{
  if (!webViewHandle)
    return;

  HWND webView = static_cast<HWND>(webViewHandle);

  // A child window with no parent is invalid, so return it to a popup before detaching
  ShowWindow(webView, SW_HIDE);
  SetWindowLongPtrW(webView, GWL_STYLE, WS_POPUP);
  SetParent(webView, nullptr);
}

void resizeWebView(void* webViewHandle, int width, int height)
{
  if (!webViewHandle)
    return;

  SetWindowPos(static_cast<HWND>(webViewHandle), nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

// The helper view exists for AudioUnit v2, which asks for a view before it has a parent
// to put it in. No Windows plugin format does that, so there is nothing to wrap: the
// WebView's own window is returned for the caller to embed, and it is destroyed with the WebView.
void* createWebViewHelper(void* webViewHandle, int width, int height, void (*destroyCallback)(void*), void* callbackContext)
{
  static_cast<void>(destroyCallback);
  static_cast<void>(callbackContext);

  resizeWebView(webViewHandle, width, height);
  return webViewHandle;
}

void releaseWebViewHelper(void* helperHandle) { static_cast<void>(helperHandle); }

} // namespace mplug::faust

#endif // _WIN32
