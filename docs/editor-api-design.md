# Editor/GUI API Design

This document describes how MPlug will support plugin editors (GUIs) across different plugin formats. MPlug itself does not provide a GUI framework - it provides hooks for users to attach their own UI implementation.

## Design Philosophy

1. **MPlug is headless by default** - audio processing works without any GUI code
2. **Editor support is opt-in** - plugins declare editor capability via concept detection
3. **Bring your own UI framework** - MPlug passes native window handles, user creates views
4. **Format differences are abstracted** - single API works across CLAP, VST3, AudioUnit

## Format-Specific GUI Mechanisms

### CLAP (`clap/ext/gui.h`)

CLAP uses an extension-based approach where the plugin implements `clap_plugin_gui`:

```c
typedef struct clap_plugin_gui {
    bool (*is_api_supported)(plugin, api, is_floating);
    bool (*create)(plugin, api, is_floating);
    void (*destroy)(plugin);
    bool (*set_scale)(plugin, scale);           // DPI scaling (not for Cocoa)
    bool (*get_size)(plugin, *width, *height);
    bool (*can_resize)(plugin);
    bool (*adjust_size)(plugin, *width, *height);
    bool (*set_size)(plugin, width, height);
    bool (*set_parent)(plugin, *window);        // Receives clap_window_t
    bool (*show)(plugin);
    bool (*hide)(plugin);
} clap_plugin_gui_t;
```

**Window handle:** `clap_window_t` union containing `NSView*` (Cocoa), `HWND` (Win32), or `unsigned long` (X11).

**Resize flow:** Plugin calls `clap_host_gui->request_resize(width, height)`, host approves/rejects.

**Scale factor:** Host calls `set_scale()` for DPI awareness. Not used for Cocoa (logical pixels).

### VST3 (`IPlugView` + `IPlugViewContentScaleSupport`)

VST3 uses a COM-style interface:

```cpp
class IPlugView : public FUnknown {
    tresult isPlatformTypeSupported(FIDString type);
    tresult attached(void* parent, FIDString type);  // NSView/HWND/UIView/X11
    tresult removed();
    tresult getSize(ViewRect* size);
    tresult onSize(ViewRect* newSize);
    tresult canResize();
    tresult checkSizeConstraint(ViewRect* rect);
    tresult setFrame(IPlugFrame* frame);
    // ... keyboard/mouse handling
};

class IPlugFrame : public FUnknown {
    tresult resizeView(IPlugView* view, ViewRect* newSize);
};
```

**High DPI Support (Windows):** Must implement `IPlugViewContentScaleSupport`:

```cpp
class IPlugViewContentScaleSupport : public FUnknown {
    tresult setContentScaleFactor(ScaleFactor factor);
};
```

The host calls `setContentScaleFactor()`:
- Before or after `attached()` is called
- When window moves to monitor with different scaling
- Plugin must scale its view and call `IPlugFrame::resizeView()`

**Critical:** `setContentScaleFactor()` may be called before `setFrame()` - plugin must handle this case and return scaled size from `getSize()`.

### AudioUnit v2 (The Peculiar One)

AU v2 has a fundamentally different architecture:

1. **View is a separate factory class**, not part of the AU component
2. **Communication is by value, never by reference** - view may run in separate process
3. **Host queries for view** via `kAudioUnitProperty_CocoaUI` property

**Host workflow:**
```objc
AudioUnitCocoaViewInfo cocoaViewInfo;
UInt32 dataSize = sizeof(cocoaViewInfo);
AudioUnitGetProperty(au, kAudioUnitProperty_CocoaUI,
                     kAudioUnitScope_Global, 0, &cocoaViewInfo, &dataSize);

// cocoaViewInfo contains:
// - mCocoaAUViewBundleLocation: NSURL to view bundle
// - mCocoaAUViewClass[]: array of view class names
```

**View factory protocol:**
```objc
@protocol AUCocoaUIBase
- (NSView*)uiViewForAudioUnit:(AudioUnit)au withSize:(NSSize)preferredSize;
@end
```

**Key constraints:**
- View must work whether AU is initialized or not
- View must continue working if host uninitializes AU
- Parameter changes use Audio Unit Event API (`AUParameterSet`, `AUParameterListenerNotify`)
- Parameter gestures use `kAudioUnitEvent_BeginParameterChangeGesture` / `EndParameterChangeGesture`

### AudioUnit v3

AUv3 uses App Extension architecture:

```swift
class MyAUViewController: AUViewController, AUAudioUnitFactory {
    func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        // Return your AUAudioUnit instance
    }
}
```

**Key differences from v2:**
- View and AU may load in any order - must handle both cases
- Host requests view via `requestViewController(completionHandler:)`
- Uses `preferredContentSize` for sizing
- Extension runs in separate process
- No `kAudioUnitProperty_CocoaUI` - uses `kAudioUnitProperty_RequestViewController`

## Proposed MPlug API

### Type Definitions

```cpp
// In mplug_types.h

namespace mplug {

struct EditorSize {
    int width;
    int height;
};

enum class WindowType {
    Unknown,
    Cocoa,      // macOS NSView*
    UIKit,      // iOS UIView*
    Win32,      // Windows HWND
    X11,        // Linux X11 Window
};

} // namespace mplug
```

### Editor Concept

```cpp
// In mplug_plugin.h

namespace mplug {

// Detect if plugin supports an editor
template<typename T>
concept HasEditor = requires {
    // Required: static editor info
    { T::hasEditor() } -> std::convertible_to<bool>;
    { T::defaultEditorSize() } -> std::same_as<EditorSize>;
};

template<typename T>
concept HasEditorLifecycle = HasEditor<T> && requires(T& plugin, void* parent, WindowType type) {
    // Required: lifecycle methods
    { plugin.createEditor(parent, type) } -> std::convertible_to<void*>;
    { plugin.destroyEditor() } -> std::same_as<void>;
};

template<typename T>
concept HasResizableEditor = HasEditor<T> && requires(T& plugin, int w, int h) {
    { T::editorResizable() } -> std::convertible_to<bool>;
    { plugin.constrainEditorSize(w, h) } -> std::same_as<void>;
    { plugin.onEditorResize(w, h) } -> std::same_as<void>;
};

template<typename T>
concept HasScalableEditor = HasEditor<T> && requires(T& plugin, float scale) {
    { plugin.setEditorScale(scale) } -> std::same_as<void>;
};

} // namespace mplug
```

### Plugin Implementation Example

```cpp
class MyPlugin {
public:
    // === Audio processing (existing) ===
    static constexpr std::string_view name() { return "My Plugin"; }
    // ... parameters, buses, process(), etc.

    // === Editor support (opt-in) ===
    static constexpr bool hasEditor() { return true; }
    static constexpr mplug::EditorSize defaultEditorSize() { return {800, 600}; }

    // Called when host wants to open the editor
    // parent: native view/window handle (NSView*, HWND, etc.)
    // type: indicates which platform API
    // Returns: the created child view (NSView*, HWND, etc.) or nullptr on failure
    void* createEditor(void* parent, mplug::WindowType type) {
        // User creates their view here using their preferred framework
        // (JUCE, Qt, Dear ImGui, native, etc.)
        // Attach to parent window
        // Return the created view
        return mEditorView;
    }

    void destroyEditor() {
        // Clean up editor resources
        mEditorView = nullptr;
    }

    // === Optional: Resizable editor ===
    static constexpr bool editorResizable() { return true; }

    // Called during resize drag - adjust w/h to valid size
    void constrainEditorSize(int& width, int& height) {
        // Enforce minimum size
        width = std::max(width, 400);
        height = std::max(height, 300);
        // Enforce aspect ratio if desired
    }

    // Called after resize completes
    void onEditorResize(int width, int height) {
        // Update your UI layout
    }

    // === Optional: DPI scaling (important for Windows) ===
    void setEditorScale(float scaleFactor) {
        mScaleFactor = scaleFactor;
        // Recalculate sizes, redraw at new scale
        // May need to request resize from adapter
    }

private:
    void* mEditorView = nullptr;
    float mScaleFactor = 1.0f;
};
```

### Adapter Responsibilities

Each format adapter handles the format-specific details:

#### CLAP Adapter

```cpp
// Implement clap_plugin_gui extension
static const clap_plugin_gui sGui = {
    .is_api_supported = [](auto* plugin, const char* api, bool floating) {
        // Return true for supported APIs (cocoa, win32, x11)
    },
    .create = [](auto* plugin, const char* api, bool floating) {
        // Store API type, prepare for set_parent
    },
    .set_parent = [](auto* plugin, const clap_window_t* window) {
        auto type = windowTypeFromClapApi(window->api);
        self->mEditorView = self->mPlugin.createEditor(window->cocoa, type);
        return self->mEditorView != nullptr;
    },
    .destroy = [](auto* plugin) {
        self->mPlugin.destroyEditor();
    },
    .set_scale = [](auto* plugin, double scale) {
        if constexpr (HasScalableEditor<PluginType>) {
            self->mPlugin.setEditorScale(static_cast<float>(scale));
            return true;
        }
        return false;
    },
    // ... size methods delegate to plugin
};
```

#### VST3 Adapter

```cpp
// Create IPlugView implementation
class MPlugView : public IPlugView, public IPlugViewContentScaleSupport {
    tresult attached(void* parent, FIDString type) override {
        auto windowType = windowTypeFromVST3(type);
        mView = mPlugin.createEditor(parent, windowType);
        return mView ? kResultOk : kResultFalse;
    }

    tresult removed() override {
        mPlugin.destroyEditor();
        return kResultOk;
    }

    tresult setContentScaleFactor(ScaleFactor factor) override {
        if constexpr (HasScalableEditor<PluginType>) {
            mPlugin.setEditorScale(factor);
            // May need to call mFrame->resizeView()
            return kResultOk;
        }
        return kResultFalse;
    }
    // ...
};
```

#### AudioUnit v2 Adapter

AU v2 requires special handling due to its factory-based architecture:

**Option 1: Generated Objective-C factory class**

```cpp
// Macro generates the AUCocoaUIBase factory
#define MPLUG_AU_VIEW_FACTORY(PluginClass) \
@interface PluginClass##ViewFactory : NSObject <AUCocoaUIBase> @end \
@implementation PluginClass##ViewFactory \
- (NSView*)uiViewForAudioUnit:(AudioUnit)au withSize:(NSSize)size { \
    auto* adapter = getAdapterFromAudioUnit(au); \
    return (NSView*)adapter->createEditorView(size); \
} \
@end
```

**Option 2: Plugin provides view factory**

For maximum flexibility, plugin author implements the Objective-C factory:

```cpp
template<typename T>
concept HasAUViewFactory = requires {
    { T::auViewFactoryClass() } -> std::convertible_to<const char*>;
};
```

The adapter then reports this class via `kAudioUnitProperty_CocoaUI`.

#### AudioUnit v3 Adapter

AUv3 requires the plugin to be structured as an App Extension with `AUViewController`:

```swift
// User must provide this - MPlug can provide a template
class MyPluginViewController: AUViewController {
    var plugin: UnsafeMutableRawPointer?  // Pointer to C++ plugin

    override func viewDidLoad() {
        // Call plugin.createEditor(self.view, .UIKit)
    }
}
```

Due to the App Extension architecture, AUv3 editor support requires more user involvement than other formats.

## Platform-Specific Considerations

### macOS (Cocoa)

- Uses logical points (not pixels) - no scale factor needed
- `NSView` works directly with host's view hierarchy
- AU v2 view factory runs in host's process (or separate via XPC for sandboxed hosts)

### iOS (UIKit)

- Uses logical points - no scale factor needed
- `UIView` embedded in host's view controller
- AUv3 only - runs as App Extension

### Windows (Win32)

- Uses physical pixels - **must handle DPI scaling**
- VST3: Implement `IPlugViewContentScaleSupport`
- CLAP: Implement `set_scale()`
- Scale factor can change when window moves between monitors
- Common issues:
  - Host may call `setContentScaleFactor()` before `setFrame()`
  - Different hosts handle "Auto-Scale Plugin Window" differently
  - Test with 100%, 125%, 150%, 200% scaling

### Linux (X11)

- Uses physical pixels
- XEmbed protocol for embedding
- VST3 and CLAP both support X11
- Wayland support is limited (floating windows only in CLAP)

## Parameter Synchronization

When the editor is open, parameter changes can come from:
1. **User interaction** - knob/slider in editor
2. **Host automation** - DAW plays back automation
3. **Preset load** - host or plugin loads preset

### From Editor to Host

```cpp
// In editor code, when user changes a parameter:
void onKnobChanged(int paramIndex, double newValue) {
    // 1. Begin gesture (tells host automation recording is starting)
    mAdapter->beginParameterGesture(paramIndex);

    // 2. Set value (updates host and plugin)
    mAdapter->setParameterFromEditor(paramIndex, newValue);

    // 3. End gesture (when mouse released)
    mAdapter->endParameterGesture(paramIndex);
}
```

### From Host to Editor

```cpp
// Adapter calls this when host changes parameter
void onParameterChangedByHost(int paramIndex, double newValue) {
    if (mEditorOpen) {
        // Update editor UI (must be thread-safe - may be called from audio thread)
        mEditor->updateParameter(paramIndex, newValue);
    }
}
```

### Proposed Interface

```cpp
// Adapter provides this interface to editor
class EditorHost {
public:
    virtual void beginParameterGesture(int paramIndex) = 0;
    virtual void endParameterGesture(int paramIndex) = 0;
    virtual void setParameterFromEditor(int paramIndex, double normalizedValue) = 0;
    virtual double getParameterValue(int paramIndex) const = 0;

    // Request window resize (plugin-initiated)
    virtual bool requestResize(int width, int height) = 0;
};

// Plugin can optionally receive this
template<typename T>
concept HasEditorHost = requires(T& plugin, EditorHost* host) {
    { plugin.setEditorHost(host) } -> std::same_as<void>;
};
```

## Open Questions

1. **AU v2 view factory generation**: Should MPlug generate the Objective-C factory class, or require users to provide it?

2. **AUv3 support level**: Given the App Extension complexity, should MPlug provide full AUv3 editor support or just document how to do it?

3. **Thread safety**: Parameter changes from host may come from audio thread. Should MPlug provide thread-safe queuing, or leave this to the user's UI framework?

4. **Timer/idle support**: Some hosts provide idle callbacks, others don't. Should MPlug abstract this?

## References

- [CLAP GUI Extension](https://github.com/free-audio/clap/blob/main/include/clap/ext/gui.h)
- [VST3 IPlugView](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/API+Documentation/Index.html)
- [VST3 Content Scale Support](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.6.6/IPlugViewContentScaleSupport.html)
- [Apple Audio Unit View Documentation](https://developer.apple.com/library/archive/documentation/MusicAudio/Conceptual/AudioUnitProgrammingGuide/TheAudioUnitView/TheAudioUnitView.html)
- [Apple AUv3 App Extension Guide](https://developer.apple.com/library/archive/documentation/General/Conceptual/ExtensibilityPG/AudioUnit.html)
- [iPlug2 IEditorDelegate](https://iplug2.github.io/docs/class_i_editor_delegate.html)
