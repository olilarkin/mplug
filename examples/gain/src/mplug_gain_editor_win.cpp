// Win32 editor implementation for MPlugGain

#include "mplug_gain.h"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{

LRESULT CALLBACK EditorWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
  switch (uMsg)
  {
    case WM_PAINT:
    {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);

      // Fill background with dark gray
      RECT rect;
      GetClientRect(hwnd, &rect);
      HBRUSH bgBrush = CreateSolidBrush(RGB(51, 51, 64));
      FillRect(hdc, &rect, bgBrush);
      DeleteObject(bgBrush);

      // Draw text
      SetBkMode(hdc, TRANSPARENT);
      SetTextColor(hdc, RGB(255, 255, 255));

      HFONT hFont = CreateFontW(
          24, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
      HFONT hOldFont = static_cast<HFONT>(SelectObject(hdc, hFont));

      const wchar_t* text = L"MPlug Gain - Editor works!";
      DrawTextW(hdc, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

      SelectObject(hdc, hOldFont);
      DeleteObject(hFont);

      EndPaint(hwnd, &ps);
      return 0;
    }

    case WM_ERASEBKGND:
      return 1;  // Prevent flicker

    default:
      return DefWindowProcW(hwnd, uMsg, wParam, lParam);
  }
}

const wchar_t* const kEditorWindowClass = L"MPlugGainEditor";
bool sWindowClassRegistered = false;

void registerWindowClass()
{
  if (sWindowClassRegistered)
    return;

  WNDCLASSEXW wc = {};
  wc.cbSize = sizeof(WNDCLASSEXW);
  wc.style = CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = EditorWindowProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = kEditorWindowClass;

  RegisterClassExW(&wc);
  sWindowClassRegistered = true;
}

}  // namespace

void* MPlugGain::createEditor(void* parentView, mplug::WindowType windowType)
{
  if (windowType != mplug::WindowType::Win32)
  {
    return nullptr;
  }

  registerWindowClass();

  HWND parentHwnd = static_cast<HWND>(parentView);

  HWND editorHwnd = CreateWindowExW(
      0,
      kEditorWindowClass,
      L"MPlugGainEditor",
      WS_CHILD | WS_VISIBLE,
      0, 0, 400, 300,
      parentHwnd,
      nullptr,
      GetModuleHandleW(nullptr),
      nullptr);

  mEditorView = static_cast<void*>(editorHwnd);
  return mEditorView;
}

void MPlugGain::destroyEditor()
{
  if (mEditorView)
  {
    DestroyWindow(static_cast<HWND>(mEditorView));
    mEditorView = nullptr;
  }
}

#endif  // _WIN32
