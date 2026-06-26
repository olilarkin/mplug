// Generic (non-Apple) implementation of the app screenshot-capture interface.
// Window capture is not yet implemented on Windows/Linux, so captureWindow()
// returns a failure result; generateScreenshotPath() is fully portable.

#include "mplug_app_capture.h"

#include <ctime>
#include <filesystem>

namespace mplug::app
{

CaptureResult captureWindow(void* /*windowHandle*/, const std::string& /*outputPath*/, const CaptureOptions& /*options*/)
{
  CaptureResult result;
  result.success = false;
  result.errorMessage = "Screenshot capture is not implemented on this platform";
  return result;
}

std::string generateScreenshotPath(const char* appName, CaptureFormat format)
{
  namespace fs = std::filesystem;

  const char* ext = (format == CaptureFormat::PNG) ? "png" : "jpg";

  std::time_t now = std::time(nullptr);
  std::tm tmBuf{};
#if defined(_WIN32)
  localtime_s(&tmBuf, &now);
#else
  localtime_r(&now, &tmBuf);
#endif
  char timestamp[32];
  std::strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", &tmBuf);

  std::string name = (appName && *appName) ? appName : "Plugin";
  fs::path path = fs::temp_directory_path() / (name + "_screenshot_" + timestamp + "." + ext);
  return path.string();
}

} // namespace mplug::app
