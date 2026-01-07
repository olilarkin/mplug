#include "mplug_app_capture.h"

#import <Cocoa/Cocoa.h>
#include <cstdlib>
#include <ctime>

namespace mplug::app
{

CaptureResult captureWindow(void* windowHandle, const std::string& outputPath, const CaptureOptions& options)
{
  CaptureResult result;

  if (!windowHandle || outputPath.empty())
  {
    result.errorMessage = "Invalid window handle or output path";
    return result;
  }

  @autoreleasepool
  {
    NSWindow* window = (__bridge NSWindow*)windowHandle;
    NSView* contentView = [window contentView];

    if (!contentView)
    {
      result.errorMessage = "Failed to get content view";
      return result;
    }

    // Get the content view bounds (excludes window chrome)
    NSRect bounds = [contentView bounds];

    // Create a bitmap representation by rendering the view
    NSBitmapImageRep* bitmap = [contentView bitmapImageRepForCachingDisplayInRect:bounds];
    if (!bitmap)
    {
      result.errorMessage = "Failed to create bitmap for view";
      return result;
    }

    // Render the view into the bitmap
    [contentView cacheDisplayInRect:bounds toBitmapImageRep:bitmap];

    // Scale the image if needed
    NSBitmapImageRep* outputBitmap = bitmap;
    if (options.scale < 1.0f && options.scale > 0.0f)
    {
      NSInteger scaledWidth = static_cast<NSInteger>(bounds.size.width * options.scale);
      NSInteger scaledHeight = static_cast<NSInteger>(bounds.size.height * options.scale);

      // Create a new scaled bitmap
      NSBitmapImageRep* scaledBitmap = [[NSBitmapImageRep alloc]
          initWithBitmapDataPlanes:nil
                        pixelsWide:scaledWidth
                        pixelsHigh:scaledHeight
                     bitsPerSample:8
                   samplesPerPixel:4
                          hasAlpha:YES
                          isPlanar:NO
                    colorSpaceName:NSDeviceRGBColorSpace
                      bitmapFormat:NSBitmapFormatAlphaFirst
                       bytesPerRow:0
                      bitsPerPixel:32];

      if (scaledBitmap)
      {
        // Draw the original bitmap scaled down
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext* context = [NSGraphicsContext graphicsContextWithBitmapImageRep:scaledBitmap];
        [NSGraphicsContext setCurrentContext:context];

        NSImage* sourceImage = [[NSImage alloc] initWithSize:bounds.size];
        [sourceImage addRepresentation:bitmap];

        [sourceImage drawInRect:NSMakeRect(0, 0, scaledWidth, scaledHeight)
                       fromRect:NSZeroRect
                      operation:NSCompositingOperationCopy
                       fraction:1.0];

        [NSGraphicsContext restoreGraphicsState];
        outputBitmap = scaledBitmap;
      }
    }

    // Encode to the requested format
    NSData* imageData = nil;
    if (options.format == CaptureFormat::JPEG)
    {
      NSDictionary* properties = @{
        NSImageCompressionFactor : @(options.jpegQuality)
      };
      imageData = [outputBitmap representationUsingType:NSBitmapImageFileTypeJPEG properties:properties];
    }
    else
    {
      imageData = [outputBitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    }

    if (!imageData)
    {
      result.errorMessage = "Failed to encode image";
      return result;
    }

    NSString* filePath = [NSString stringWithUTF8String:outputPath.c_str()];
    if ([imageData writeToFile:filePath atomically:YES])
    {
      result.success = true;
      result.outputPath = outputPath;
    }
    else
    {
      result.errorMessage = "Failed to write image file to: " + outputPath;
    }
  }

  return result;
}

std::string generateScreenshotPath(const char* appName, CaptureFormat format)
{
  char timestamp[32];
  std::time_t now = std::time(nullptr);
  std::strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", std::localtime(&now));

  const char* tmpDir = std::getenv("TMPDIR");
  std::string path = (tmpDir ? tmpDir : "/tmp/");
  path += appName;
  path += "_screenshot_";
  path += timestamp;
  path += (format == CaptureFormat::JPEG) ? ".jpg" : ".png";

  return path;
}

} // namespace mplug::app
