#pragma once

#include <AudioUnit/AudioUnit.h>

namespace mplug::au
{

// Custom property ID used to retrieve the editor host from the AudioUnit
// Using a high property ID to avoid conflicts with standard properties
static const AudioUnitPropertyID kMPlugEditorHostPropertyID = UINT32_MAX - 200;

// Interface that the adapter's editor host must implement
// This is used by the Cocoa UI factory to create the editor view
class MPlugAUEditorHost
{
public:
  virtual ~MPlugAUEditorHost() = default;
  virtual bool hasEditor() const = 0;
  virtual void* createEditor(void* parentView) = 0;
  virtual void destroyEditor() = 0;
  virtual int getDefaultEditorWidth() const = 0;
  virtual int getDefaultEditorHeight() const = 0;

  // Whether the editor opts in to host-driven resizing.
  virtual bool editorResizable() const = 0;

  // Notify the plugin that the host resized the Cocoa view to width x height
  // (logical points). Default no-op so non-resizable plugins need do nothing.
  virtual void onEditorResize(int /*width*/, int /*height*/) {}
};

} // namespace mplug::au
