// Windows implementation of the app screenshot-capture interface.
// Captures the client area of the window (no title bar, menu or borders) and
// encodes it with GDI+. generateScreenshotPath() lives in mplug_app_capture_generic.cpp.

#include "mplug_app_capture.h"

#if defined(_WIN32)

  #include <algorithm>
  #include <memory>
  #include <string>

  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>

// GDI+ headers use unqualified min/max, which NOMINMAX removes
namespace Gdiplus
{
using std::max;
using std::min;
} // namespace Gdiplus

  #include <gdiplus.h>

namespace mplug::app
{

namespace
{

// PrintWindow flag that asks the compositor for the window contents, so GPU-composited
// children such as WebView2 are captured. Not defined by older SDK headers.
constexpr UINT kPrintWindowRenderFullContent = 0x00000002;

std::wstring toWideString(const std::string& utf8)
{
  if (utf8.empty())
  {
    return {};
  }

  const int length = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring wide(static_cast<std::size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), length);
  return wide;
}

bool findEncoder(const wchar_t* mimeType, CLSID& encoderId)
{
  UINT encoderCount = 0;
  UINT byteCount = 0;
  if (Gdiplus::GetImageEncodersSize(&encoderCount, &byteCount) != Gdiplus::Ok || byteCount == 0)
  {
    return false;
  }

  auto storage = std::make_unique<BYTE[]>(byteCount);
  auto* encoders = reinterpret_cast<Gdiplus::ImageCodecInfo*>(storage.get());
  if (Gdiplus::GetImageEncoders(encoderCount, byteCount, encoders) != Gdiplus::Ok)
  {
    return false;
  }

  for (UINT i = 0; i < encoderCount; ++i)
  {
    if (std::wstring(encoders[i].MimeType) == mimeType)
    {
      encoderId = encoders[i].Clsid;
      return true;
    }
  }

  return false;
}

// Starts GDI+ for the lifetime of the object
struct GdiplusSession
{
  GdiplusSession()
  {
    Gdiplus::GdiplusStartupInput input;
    mStarted = Gdiplus::GdiplusStartup(&mToken, &input, nullptr) == Gdiplus::Ok;
  }

  ~GdiplusSession()
  {
    if (mStarted)
    {
      Gdiplus::GdiplusShutdown(mToken);
    }
  }

  bool mStarted = false;
  ULONG_PTR mToken = 0;
};

// Renders the whole window (frame included) into a new bitmap. Returns nullptr on failure.
HBITMAP renderWindow(HWND window, int width, int height)
{
  HDC screenContext = GetDC(nullptr);
  HDC memoryContext = CreateCompatibleDC(screenContext);
  HBITMAP bitmap = CreateCompatibleBitmap(screenContext, width, height);
  ReleaseDC(nullptr, screenContext);

  if (!memoryContext || !bitmap)
  {
    if (bitmap)
    {
      DeleteObject(bitmap);
    }
    if (memoryContext)
    {
      DeleteDC(memoryContext);
    }
    return nullptr;
  }

  HGDIOBJ previous = SelectObject(memoryContext, bitmap);
  const BOOL printed = PrintWindow(window, memoryContext, kPrintWindowRenderFullContent);
  SelectObject(memoryContext, previous);
  DeleteDC(memoryContext);

  if (!printed)
  {
    DeleteObject(bitmap);
    return nullptr;
  }

  return bitmap;
}

} // namespace

CaptureResult captureWindow(void* windowHandle, const std::string& outputPath, const CaptureOptions& options)
{
  CaptureResult result;

  HWND window = static_cast<HWND>(windowHandle);
  if (!window || !IsWindow(window) || outputPath.empty())
  {
    result.errorMessage = "Invalid window handle or output path";
    return result;
  }

  // Locate the client area within the window rectangle, so the chrome can be cropped away
  RECT windowRect{};
  RECT clientRect{};
  POINT clientOrigin{0, 0};
  if (!GetWindowRect(window, &windowRect) || !GetClientRect(window, &clientRect) || !ClientToScreen(window, &clientOrigin))
  {
    result.errorMessage = "Failed to get window bounds";
    return result;
  }

  const int windowWidth = windowRect.right - windowRect.left;
  const int windowHeight = windowRect.bottom - windowRect.top;
  const int clientWidth = clientRect.right - clientRect.left;
  const int clientHeight = clientRect.bottom - clientRect.top;
  const int clientLeft = clientOrigin.x - windowRect.left;
  const int clientTop = clientOrigin.y - windowRect.top;

  if (clientWidth <= 0 || clientHeight <= 0)
  {
    result.errorMessage = "Window has no content area (is it minimized?)";
    return result;
  }

  GdiplusSession gdiplus;
  if (!gdiplus.mStarted)
  {
    result.errorMessage = "Failed to start GDI+";
    return result;
  }

  HBITMAP windowBitmap = renderWindow(window, windowWidth, windowHeight);
  if (!windowBitmap)
  {
    result.errorMessage = "Failed to render window contents";
    return result;
  }

  {
    Gdiplus::Bitmap source(windowBitmap, nullptr);

    const float scale = (options.scale > 0.0f && options.scale < 1.0f) ? options.scale : 1.0f;
    const int outputWidth = std::max(1, static_cast<int>(static_cast<float>(clientWidth) * scale));
    const int outputHeight = std::max(1, static_cast<int>(static_cast<float>(clientHeight) * scale));

    // Crop to the client area and scale in one draw
    Gdiplus::Bitmap output(outputWidth, outputHeight, PixelFormat24bppRGB);
    {
      Gdiplus::Graphics graphics(&output);
      graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
      graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

      // Stops the bicubic filter blending the edge pixels with transparent black
      Gdiplus::ImageAttributes attributes;
      attributes.SetWrapMode(Gdiplus::WrapModeTileFlipXY);

      graphics.DrawImage(&source, Gdiplus::Rect(0, 0, outputWidth, outputHeight), clientLeft, clientTop, clientWidth, clientHeight, Gdiplus::UnitPixel, &attributes);
    }

    const bool isJpeg = options.format == CaptureFormat::JPEG;
    CLSID encoderId{};
    if (!findEncoder(isJpeg ? L"image/jpeg" : L"image/png", encoderId))
    {
      result.errorMessage = "Failed to find image encoder";
    }
    else
    {
      ULONG quality = static_cast<ULONG>(std::clamp(options.jpegQuality, 0.0f, 1.0f) * 100.0f);
      Gdiplus::EncoderParameters parameters{};
      parameters.Count = 1;
      parameters.Parameter[0].Guid = Gdiplus::EncoderQuality;
      parameters.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
      parameters.Parameter[0].NumberOfValues = 1;
      parameters.Parameter[0].Value = &quality;

      const auto status = output.Save(toWideString(outputPath).c_str(), &encoderId, isJpeg ? &parameters : nullptr);
      if (status == Gdiplus::Ok)
      {
        result.success = true;
        result.outputPath = outputPath;
      }
      else
      {
        result.errorMessage = "Failed to write image file to: " + outputPath;
      }
    }
  }

  // The GDI+ bitmaps must be destroyed before the HBITMAP they were created from
  DeleteObject(windowBitmap);

  return result;
}

} // namespace mplug::app

#endif // _WIN32
