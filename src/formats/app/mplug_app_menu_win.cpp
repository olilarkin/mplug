// Windows implementation of the standalone app's menu bar.
// The macOS equivalent is the application menu built in mplug_app_adapter.h.

#include "mplug_app_menu.h"

#if defined(_WIN32)

  #include <cstring>
  #include <memory>
  #include <string>
  #include <utility>

  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>

  #include <commctrl.h>

namespace mplug::app
{

namespace
{

enum MenuCommand : UINT
{
  kMenuCommandPreferences = 0x4D01,
  kMenuCommandExit,
  kMenuCommandScreenshot,
  kMenuCommandAbout
};

constexpr UINT_PTR kMenuSubclassId = 0x4D504C47; // 'MPLG'

struct MenuState
{
  ApplicationMenuCallbacks callbacks;
  std::wstring applicationName;
};

std::wstring toWideString(const char* utf8)
{
  if (!utf8 || !*utf8)
  {
    return {};
  }

  const int byteCount = static_cast<int>(std::strlen(utf8));
  const int length = MultiByteToWideChar(CP_UTF8, 0, utf8, byteCount, nullptr, 0);
  if (length <= 0)
  {
    return {};
  }

  std::wstring wide(static_cast<std::size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8, byteCount, wide.data(), length);
  return wide;
}

void showAbout(HWND window, const std::wstring& applicationName)
{
  const std::wstring title = L"About " + applicationName;
  const std::wstring text = applicationName + L"\n\nBuilt with MPLUG";
  MessageBoxW(window, text.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
}

LRESULT CALLBACK menuWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR subclassId, DWORD_PTR referenceData)
{
  auto* state = reinterpret_cast<MenuState*>(referenceData);

  switch (message)
  {
  case WM_COMMAND: {
    // HIWORD is zero for menu selections; lParam is zero unless a control sent the message
    if (HIWORD(wParam) != 0 || lParam != 0)
    {
      break;
    }

    switch (LOWORD(wParam))
    {
    case kMenuCommandPreferences:
      if (state->callbacks.showPreferences)
      {
        state->callbacks.showPreferences();
      }
      return 0;

    case kMenuCommandScreenshot:
      if (state->callbacks.takeScreenshot)
      {
        state->callbacks.takeScreenshot();
      }
      return 0;

    case kMenuCommandAbout:
      showAbout(window, state->applicationName);
      return 0;

    case kMenuCommandExit:
      // Close the window the same way the title bar button does, so the app shuts down cleanly
      PostMessageW(window, WM_CLOSE, 0, 0);
      return 0;

    default:
      break;
    }
    break;
  }

  case WM_KEYDOWN: {
    // Shortcuts for when the window itself has keyboard focus. A WebView takes the key
    // presses while it has focus, so the generated UI forwards the same shortcuts itself.
    const bool controlDown = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool shiftDown = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

    if (controlDown && !shiftDown && wParam == VK_OEM_COMMA)
    {
      PostMessageW(window, WM_COMMAND, kMenuCommandPreferences, 0);
      return 0;
    }

    if (controlDown && shiftDown && wParam == 'S')
    {
      PostMessageW(window, WM_COMMAND, kMenuCommandScreenshot, 0);
      return 0;
    }
    break;
  }

  case WM_NCDESTROY:
    RemoveWindowSubclass(window, menuWindowProc, subclassId);
    delete state;
    break;

  default:
    break;
  }

  return DefSubclassProc(window, message, wParam, lParam);
}

void appendItem(HMENU menu, UINT command, const wchar_t* text, bool enabled) { AppendMenuW(menu, MF_STRING | (enabled ? MF_ENABLED : MF_GRAYED), command, text); }

} // namespace

void installApplicationMenu(void* windowHandle, const char* applicationName, ApplicationMenuCallbacks callbacks)
{
  HWND window = static_cast<HWND>(windowHandle);
  if (!window || !IsWindow(window))
  {
    return;
  }

  auto state = std::make_unique<MenuState>();
  state->applicationName = toWideString(applicationName);
  if (state->applicationName.empty())
  {
    state->applicationName = L"Plugin";
  }

  HMENU menuBar = CreateMenu();

  HMENU fileMenu = CreatePopupMenu();
  appendItem(fileMenu, kMenuCommandPreferences, L"&Preferences...\tCtrl+,", static_cast<bool>(callbacks.showPreferences));
  AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
  appendItem(fileMenu, kMenuCommandExit, L"E&xit", true);
  AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"&File");

  HMENU debugMenu = CreatePopupMenu();
  appendItem(debugMenu, kMenuCommandScreenshot, L"Take &Screenshot\tCtrl+Shift+S", static_cast<bool>(callbacks.takeScreenshot));
  AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(debugMenu), L"&Debug");

  HMENU helpMenu = CreatePopupMenu();
  const std::wstring aboutText = L"&About " + state->applicationName;
  appendItem(helpMenu, kMenuCommandAbout, aboutText.c_str(), true);
  AppendMenuW(menuBar, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), L"&Help");

  state->callbacks = std::move(callbacks);

  if (!SetWindowSubclass(window, menuWindowProc, kMenuSubclassId, reinterpret_cast<DWORD_PTR>(state.get())))
  {
    DestroyMenu(menuBar);
    return;
  }

  // The subclass procedure now owns the state and deletes it when the window is destroyed
  static_cast<void>(state.release());

  // The menu bar is carved out of the client area, so grow the window to give the height back.
  // Once attached, the menu is destroyed along with the window.
  RECT clientBefore{};
  GetClientRect(window, &clientBefore);

  SetMenu(window, menuBar);

  RECT clientAfter{};
  GetClientRect(window, &clientAfter);

  const int lostHeight = clientBefore.bottom - clientAfter.bottom;
  if (lostHeight > 0)
  {
    RECT windowRect{};
    GetWindowRect(window, &windowRect);
    SetWindowPos(window, nullptr, 0, 0, windowRect.right - windowRect.left, windowRect.bottom - windowRect.top + lostHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
  }

  DrawMenuBar(window);
}

} // namespace mplug::app

#endif // _WIN32
