#pragma once

#include <mplug/mplug_plugin.h>

#include "mplug_app_preferences_ui.h"
#include "mplug_app_webview_ui.h"

#include <choc/audio/io/choc_AudioMIDIPlayer.h>
#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>
#include <choc/gui/choc_DesktopWindow.h>
#include <choc/gui/choc_MessageLoop.h>
#include <choc/gui/choc_WebView.h>
#include <choc/text/choc_JSON.h>

#include <atomic>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#if defined(__APPLE__) && defined(__OBJC__)
#import <Cocoa/Cocoa.h>
#endif

// Forward declaration for preferences callback (defined in namespace below)
namespace mplug::app
{
inline std::function<void()>& getPreferencesCallback();
}

// Objective-C classes must be at global scope
#if defined(__APPLE__) && defined(__OBJC__)
// Helper class to handle Preferences menu action
@interface MPlugPreferencesHandler : NSObject
+ (instancetype)sharedHandler;
- (void)showPreferences:(id)sender;
@end

@implementation MPlugPreferencesHandler

+ (instancetype)sharedHandler
{
  static MPlugPreferencesHandler* instance = nil;
  static dispatch_once_t onceToken;
  dispatch_once(&onceToken, ^{
    instance = [[MPlugPreferencesHandler alloc] init];
  });
  return instance;
}

- (void)showPreferences:(id)sender
{
  (void)sender;
  auto& callback = mplug::app::getPreferencesCallback();
  if (callback)
  {
    callback();
  }
}

@end
#endif

namespace mplug::app
{

#if defined(__APPLE__)
// On macOS, getWindowHandle() returns NSWindow*, but editors expect NSView* (content view)
// This function is implemented in Objective-C++ when __OBJC__ is defined
inline void* getContentViewFromWindow(void* windowHandle)
{
#if defined(__OBJC__)
  NSWindow* window = (__bridge NSWindow*)windowHandle;
  return (__bridge void*)[window contentView];
#else
  // Fallback for non-ObjC compilation units - should not be reached
  return windowHandle;
#endif
}

// Static callback for preferences menu action (set by AppAdapter)
inline std::function<void()>& getPreferencesCallback()
{
  static std::function<void()> callback;
  return callback;
}

// Set up standard macOS application menu with Cmd+Q support
inline void setupMacOSApplicationMenu(const char* appName)
{
#if defined(__OBJC__)
  @autoreleasepool
  {
    NSApplication* app = [NSApplication sharedApplication];
    [app setActivationPolicy:NSApplicationActivationPolicyRegular];

    // Finish launching first to properly initialize the app
    if (![app isRunning])
    {
      [app finishLaunching];
    }

    // Create the main menu bar
    NSMenu* menuBar = [[NSMenu alloc] init];
    [app setMainMenu:menuBar];

    // Create application menu (the one with the app name)
    NSMenuItem* appMenuItem = [[NSMenuItem alloc] init];
    [menuBar addItem:appMenuItem];

    NSMenu* appMenu = [[NSMenu alloc] initWithTitle:@""];
    [appMenuItem setSubmenu:appMenu];

    // Add "About" item
    NSString* aboutTitle = [NSString stringWithFormat:@"About %s", appName];
    [appMenu addItemWithTitle:aboutTitle action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];

    [appMenu addItem:[NSMenuItem separatorItem]];

    // Add "Hide" item (Cmd+H) - nil target uses responder chain
    NSString* hideTitle = [NSString stringWithFormat:@"Hide %s", appName];
    [appMenu addItemWithTitle:hideTitle action:@selector(hide:) keyEquivalent:@"h"];

    // Add "Hide Others" item (Cmd+Option+H)
    NSMenuItem* hideOthersItem = [appMenu addItemWithTitle:@"Hide Others" action:@selector(hideOtherApplications:) keyEquivalent:@"h"];
    [hideOthersItem setKeyEquivalentModifierMask:NSEventModifierFlagCommand | NSEventModifierFlagOption];

    // Add "Show All" item
    [appMenu addItemWithTitle:@"Show All" action:@selector(unhideAllApplications:) keyEquivalent:@""];

    [appMenu addItem:[NSMenuItem separatorItem]];

    // Add "Preferences" item (Cmd+,)
    NSMenuItem* prefsItem = [appMenu addItemWithTitle:@"Preferences\u2026"
                                               action:@selector(showPreferences:)
                                        keyEquivalent:@","];
    [prefsItem setTarget:[MPlugPreferencesHandler sharedHandler]];

    [appMenu addItem:[NSMenuItem separatorItem]];

    // Add "Quit" item (Cmd+Q) - use nil target to let responder chain handle it
    NSString* quitTitle = [NSString stringWithFormat:@"Quit %s", appName];
    [appMenu addItemWithTitle:quitTitle action:@selector(terminate:) keyEquivalent:@"q"];

    // Create Window menu
    NSMenuItem* windowMenuItem = [[NSMenuItem alloc] init];
    [menuBar addItem:windowMenuItem];

    NSMenu* windowMenu = [[NSMenu alloc] initWithTitle:@"Window"];
    [windowMenuItem setSubmenu:windowMenu];

    // Add "Minimize" item (Cmd+M)
    [windowMenu addItemWithTitle:@"Minimize" action:@selector(performMiniaturize:) keyEquivalent:@"m"];

    // Add "Zoom" item
    [windowMenu addItemWithTitle:@"Zoom" action:@selector(performZoom:) keyEquivalent:@""];

    [windowMenu addItem:[NSMenuItem separatorItem]];

    // Add "Close Window" item (Cmd+W)
    [windowMenu addItemWithTitle:@"Close Window" action:@selector(performClose:) keyEquivalent:@"w"];

    // Set as Windows menu for automatic window list management
    [app setWindowsMenu:windowMenu];

    // Activate the app
    [app activateIgnoringOtherApps:YES];
  }
#else
  (void)appName;
#endif
}
#endif

struct ParameterChange
{
  std::size_t index;
  double value;
};

// Callback type for when audio settings are changed in preferences
using AudioSettingsCallback = std::function<void(const AudioSettings&)>;

template<Plugin PluginType>
class AppAdapter : public choc::audio::io::AudioMIDICallback
{
public:
  struct Options
  {
    uint32_t sampleRate = 0;
    uint32_t blockSize = 256;
    std::string inputDevice;
    std::string outputDevice;
    bool headless = false;
    std::vector<std::pair<std::size_t, double>> initialParameters;
  };

  explicit AppAdapter(const Options& options)
    : mOptions(options)
  {
    // Apply initial parameter values
    for (const auto& [index, value] : options.initialParameters)
    {
      mPlugin.setParameterValue(index, value);
    }

    // Pre-allocate channel pointer arrays
    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);
  }

  ~AppAdapter()
  {
    stop();
  }

  bool isValid() const { return mError.empty(); }
  std::string getError() const { return mError; }

  int run(choc::audio::io::AudioMIDIPlayer& audioPlayer)
  {
    // Check for audio player errors
    auto error = audioPlayer.getLastError();
    if (!error.empty())
    {
      mError = error;
      return 1;
    }

    // Store audio player reference for preferences
    mAudioPlayer = &audioPlayer;

    // Record current audio settings
    mCurrentSettings.inputDeviceID = audioPlayer.options.inputDeviceID;
    mCurrentSettings.outputDeviceID = audioPlayer.options.outputDeviceID;
    mCurrentSettings.sampleRate = audioPlayer.options.sampleRate;
    mCurrentSettings.blockSize = audioPlayer.options.blockSize;

    // Register preferences callback
    getPreferencesCallback() = [this]()
    {
      showPreferences();
    };

    // Allocate scratch buffers
    const auto maxFrameCount = mOptions.blockSize > 0 ? mOptions.blockSize : 512;
    mSilenceBuffer.resize(maxFrameCount, 0.0f);
    mDiscardBuffer.resize(maxFrameCount, 0.0f);

    // Prepare plugin
    const auto sampleRate = audioPlayer.options.sampleRate > 0 ? audioPlayer.options.sampleRate : 48000;
    mPlugin.prepare(static_cast<double>(sampleRate), static_cast<int>(maxFrameCount));

    // Initialize parameter change queue
    mParameterChangeQueue.reset(1024);

    // Attach audio callback
    audioPlayer.addCallback(*this);
    mRunning.store(true);

    if (mOptions.headless)
    {
      // Run without GUI - just block until stopped
      std::cout << "Running " << PluginType::name() << " (headless mode)\n";
      std::cout << "Press Ctrl+C to stop\n";

      while (mRunning.load())
      {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
    }
    else
    {
      // Create and show window
      createWindow();
    }

    // Cleanup
    getPreferencesCallback() = nullptr;
    audioPlayer.removeCallback(*this);
    mPlugin.reset();

    return 0;
  }

  void setSettingsCallback(AudioSettingsCallback callback)
  {
    mSettingsCallback = std::move(callback);
  }

  bool restartRequested() const { return mRestartRequested; }
  const AudioSettings& getNewSettings() const { return mCurrentSettings; }

  void stop()
  {
    mRunning.store(false);
    choc::messageloop::stop();
  }

  // AudioMIDICallback implementation
  void sampleRateChanged(double newRate) override
  {
    mPlugin.prepare(newRate, static_cast<int>(mOptions.blockSize > 0 ? mOptions.blockSize : 512));
  }

  void startBlock() override
  {
  }

  void processSubBlock(const choc::audio::AudioMIDIBlockDispatcher::Block& block, bool replaceOutput) override
  {
    const auto frameCount = block.audioOutput.getNumFrames();

    // Process pending parameter changes from UI
    ParameterChange change;
    while (mParameterChangeQueue.pop(change))
    {
      mPlugin.setParameterValue(change.index, change.value);
    }

    // Handle MIDI input (for MIDI-capable plugins)
    if constexpr (processesMidi<PluginType>())
    {
      // TODO: Convert MIDI messages to plugin's format
      (void)block.midiMessages;
    }

    // Build input channel pointers
    const auto inputChannels = std::min(
        static_cast<std::size_t>(block.audioInput.getNumChannels()),
        static_cast<std::size_t>(totalInputChannels<PluginType>()));

    for (std::size_t ch = 0; ch < inputChannels; ++ch)
    {
      mInputChannelPointers[ch] = block.audioInput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
    }
    for (std::size_t ch = inputChannels; ch < static_cast<std::size_t>(totalInputChannels<PluginType>()); ++ch)
    {
      mInputChannelPointers[ch] = mSilenceBuffer.data();
    }

    // Build output channel pointers
    const auto outputChannels = std::min(
        static_cast<std::size_t>(block.audioOutput.getNumChannels()),
        static_cast<std::size_t>(totalOutputChannels<PluginType>()));

    for (std::size_t ch = 0; ch < outputChannels; ++ch)
    {
      mOutputChannelPointers[ch] = block.audioOutput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
    }
    for (std::size_t ch = outputChannels; ch < static_cast<std::size_t>(totalOutputChannels<PluginType>()); ++ch)
    {
      mOutputChannelPointers[ch] = mDiscardBuffer.data();
    }

    // Create buffer views
    const auto pluginInputChannels = static_cast<choc::buffer::ChannelCount>(totalInputChannels<PluginType>());
    const auto pluginOutputChannels = static_cast<choc::buffer::ChannelCount>(totalOutputChannels<PluginType>());

    auto inputView = choc::buffer::createChannelArrayView(
        const_cast<const float* const*>(mInputChannelPointers.data()),
        pluginInputChannels,
        frameCount);

    auto outputView = choc::buffer::createChannelArrayView(
        mOutputChannelPointers.data(),
        pluginOutputChannels,
        frameCount);

    // Clear output if replacing
    if (replaceOutput)
    {
      outputView.clear();
    }

    // Process audio
    mPlugin.process(inputView, outputView);
  }

  void endBlock() override
  {
  }

private:
  void createWindow()
  {
#if defined(__APPLE__)
    setupMacOSApplicationMenu(std::string(PluginType::name()).c_str());
#endif

    const int defaultWidth = 400;
    const int defaultHeight = 300;

    if constexpr (hasEditor<PluginType>())
    {
      createNativeEditorWindow();
    }
    else
    {
      createWebViewWindow(defaultWidth, defaultHeight);
    }

    choc::messageloop::run();
  }

  void createNativeEditorWindow()
  {
    auto size = defaultEditorSize<PluginType>();
    if (size.width <= 0 || size.height <= 0)
    {
      size = {800, 600};
    }

    mWindow = std::make_unique<choc::ui::DesktopWindow>(choc::ui::Bounds{100, 100, size.width, size.height});
    mWindow->setWindowTitle(std::string(PluginType::name()));
    mWindow->setResizable(editorResizable<PluginType>());
    mWindow->centreWithSize(size.width, size.height);

    mWindow->windowClosed = [this]()
    {
      if (mNativeEditorView)
      {
        mPlugin.destroyEditor();
        mNativeEditorView = nullptr;
      }
      stop();
    };

    // Get platform window type and parent view
    void* parentView = nullptr;

#if defined(__APPLE__)
    auto windowType = WindowType::Cocoa;
    // On macOS, getWindowHandle() returns NSWindow*, but editors expect the content view
    parentView = getContentViewFromWindow(mWindow->getWindowHandle());
#elif defined(_WIN32)
    auto windowType = WindowType::Win32;
    parentView = mWindow->getWindowHandle();
#else
    auto windowType = WindowType::X11;
    parentView = mWindow->getWindowHandle();
#endif

    // Create the plugin's editor
    mNativeEditorView = mPlugin.createEditor(parentView, windowType);

    if (mNativeEditorView)
    {
      mWindow->setContent(mNativeEditorView);
    }

    mWindow->setVisible(true);
    mWindow->toFront();
  }

  void createWebViewWindow(int width, int height)
  {
    // Calculate height based on parameter count
    const auto paramCount = PluginType::parameterCount();
    const int paramHeight = 60;
    const int headerHeight = 80;
    const int calculatedHeight = headerHeight + static_cast<int>(paramCount) * paramHeight;
    height = std::max(height, std::min(calculatedHeight, 800));

    mWindow = std::make_unique<choc::ui::DesktopWindow>(choc::ui::Bounds{100, 100, width, height});
    mWindow->setWindowTitle(std::string(PluginType::name()));
    mWindow->setResizable(true);
    mWindow->centreWithSize(width, height);

    mWindow->windowClosed = [this]()
    {
      stop();
    };

    // Create WebView
    choc::ui::WebView::Options webViewOptions;
    webViewOptions.enableDebugMode = false;

    mWebView = std::make_unique<choc::ui::WebView>(webViewOptions);

    // Bind setParameter function for JavaScript to call
    mWebView->bind("setParameter", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() >= 2)
      {
        auto index = static_cast<std::size_t>(args[0].getInt64());
        auto value = args[1].getFloat64();

        if (index < PluginType::parameterCount())
        {
          mParameterChangeQueue.push({index, value});
        }
      }
      return {};
    });

    // Set HTML content
    auto html = generateAutoUI<PluginType>();
    mWebView->setHTML(html);

    // Initialize with current parameter values
    initializeWebViewParameters();

    // Embed WebView in window
    mWindow->setContent(mWebView->getViewHandle());

    mWindow->setVisible(true);
    mWindow->toFront();
  }

  void initializeWebViewParameters()
  {
    if (!mWebView)
      return;

    std::ostringstream script;
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      auto info = PluginType::parameterInfo(i);
      auto value = mPlugin.getParameterValue(i);
      auto formatted = formatParameterValue<PluginType>(info, value);
      script << "updateDisplay(" << i << ", " << value << ", '" << formatted << "');\n";
    }

    mWebView->evaluateJavascript(script.str());
  }

  void showPreferences()
  {
    if (!mAudioPlayer)
      return;

    // If preferences window already exists, just bring it to front
    if (mPreferencesWindow)
    {
      mPreferencesWindow->toFront();
      return;
    }

    const int width = 340;
    const int height = 220;

    mPreferencesWindow = std::make_unique<choc::ui::DesktopWindow>(choc::ui::Bounds{100, 100, width, height});
    mPreferencesWindow->setWindowTitle("Audio Preferences");
    mPreferencesWindow->setResizable(false);
    mPreferencesWindow->centreWithSize(width, height);

    mPreferencesWindow->windowClosed = [this]()
    {
      mPreferencesWebView.reset();
      mPreferencesWindow.reset();
    };

    // Create WebView for preferences
    choc::ui::WebView::Options webViewOptions;
    webViewOptions.enableDebugMode = false;

    mPreferencesWebView = std::make_unique<choc::ui::WebView>(webViewOptions);

    // Bind JavaScript functions
    mPreferencesWebView->bind("applyAudioSettings", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() >= 1)
      {
        auto jsonStr = std::string(args[0].getString());
        auto settings = choc::json::parse(jsonStr);

        AudioSettings newSettings;
        newSettings.outputDeviceID = std::string(settings["outputDeviceID"].getString());
        newSettings.inputDeviceID = std::string(settings["inputDeviceID"].getString());
        newSettings.sampleRate = static_cast<uint32_t>(settings["sampleRate"].getInt64());
        newSettings.blockSize = static_cast<uint32_t>(settings["blockSize"].getInt64());

        // Update current settings and request restart
        mCurrentSettings = newSettings;
        mRestartRequested = true;

        // Close preferences window and stop to trigger restart
        choc::messageloop::postMessage([this]()
        {
          mPreferencesWebView.reset();
          mPreferencesWindow.reset();
          stop();
        });
      }
      return {};
    });

    mPreferencesWebView->bind("closePreferencesWindow", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      // Close the preferences window on the next message loop iteration
      choc::messageloop::postMessage([this]()
      {
        mPreferencesWebView.reset();
        mPreferencesWindow.reset();
      });
      return {};
    });

    // Generate and set HTML content
    auto html = generatePreferencesUI(*mAudioPlayer, mCurrentSettings);
    mPreferencesWebView->setHTML(html);

    // Embed WebView in window
    mPreferencesWindow->setContent(mPreferencesWebView->getViewHandle());

    mPreferencesWindow->setVisible(true);
    mPreferencesWindow->toFront();
  }

  PluginType mPlugin;
  Options mOptions;
  std::string mError;
  std::atomic<bool> mRunning{false};

  // Window and UI
  std::unique_ptr<choc::ui::DesktopWindow> mWindow;
  std::unique_ptr<choc::ui::WebView> mWebView;
  void* mNativeEditorView = nullptr;

  // Preferences window
  std::unique_ptr<choc::ui::DesktopWindow> mPreferencesWindow;
  std::unique_ptr<choc::ui::WebView> mPreferencesWebView;
  choc::audio::io::AudioMIDIPlayer* mAudioPlayer = nullptr;
  AudioSettings mCurrentSettings;
  AudioSettingsCallback mSettingsCallback;
  bool mRestartRequested = false;

  // Audio processing buffers
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
  std::vector<float> mSilenceBuffer;
  std::vector<float> mDiscardBuffer;

  // Parameter change queue (UI thread -> audio thread)
  choc::fifo::SingleReaderSingleWriterFIFO<ParameterChange> mParameterChangeQueue;
};

} // namespace mplug::app
