#pragma once

#include <string>

namespace mplug::app
{

// Image format for capture
enum class CaptureFormat
{
  PNG,
  JPEG
};

// Options for capture
struct CaptureOptions
{
  CaptureFormat format = CaptureFormat::JPEG;
  float scale = 0.5f;        // Scale factor (0.5 = half size)
  float jpegQuality = 0.8f;  // JPEG quality (0.0 - 1.0)
};

// Result of a capture operation
struct CaptureResult
{
  bool success = false;
  std::string errorMessage;
  std::string outputPath;
};

// Capture the content view to an image file (excludes window chrome)
// windowHandle: Platform-specific window handle (NSWindow* on macOS, HWND on Windows)
// outputPath: Full path to save image file
// options: Capture options (format, scale, quality)
CaptureResult captureWindow(void* windowHandle, const std::string& outputPath, const CaptureOptions& options = {});

// Generate timestamped screenshot filename in temp directory
// Returns path like: /tmp/PluginName_screenshot_20260107_143022.jpg
std::string generateScreenshotPath(const char* appName, CaptureFormat format = CaptureFormat::JPEG);

} // namespace mplug::app
