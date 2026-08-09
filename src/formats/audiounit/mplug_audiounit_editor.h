#pragma once

#include <AudioUnit/AudioUnit.h>

#include <memory>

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

  // Lifetime token shared with the Cocoa view. AUv2 gives the view and the
  // AudioUnit independent lifetimes: a host may release the view before or
  // after disposing the AU. The view keeps a copy of this flag and may only
  // call back into the host while it reads true; the adapter's destructor
  // flips it to false.
  virtual std::shared_ptr<const bool> hostAliveFlag() const = 0;

  // Called by the Cocoa container view when the host releases it — AUv2's only
  // "editor window closed" signal. viewHandle is the content view handle that
  // createEditor returned for THIS view. The adapter must tear the editor down
  // only if that handle is still the current editor: hosts (e.g. REAPER) open a
  // replacement view before releasing the old one, so a stale release must not
  // destroy the newer view's editor.
  virtual void onCocoaViewReleased(void* viewHandle) = 0;
};

} // namespace mplug::au
