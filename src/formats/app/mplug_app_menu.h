#pragma once

#include <functional>

namespace mplug::app
{

// Actions behind the standalone app's menu items. An item with no callback is shown disabled.
struct ApplicationMenuCallbacks
{
  std::function<void()> showPreferences;
  std::function<void()> takeScreenshot;
};

#if defined(_WIN32)
// Adds the standalone app's menu bar (File, Debug, Help) to a top-level window.
// The window grows by the height of the menu bar, so its content area keeps its size.
// windowHandle: HWND of the window
// applicationName: UTF-8 name shown in the About item
void installApplicationMenu(void* windowHandle, const char* applicationName, ApplicationMenuCallbacks callbacks);
#endif

} // namespace mplug::app
