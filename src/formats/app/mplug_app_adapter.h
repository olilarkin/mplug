#pragma once

#include <mplug/mplug_midi.h>
#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>

#include "mplug_app_capture.h"
#include "mplug_app_menu.h"
#include "mplug_app_midi.h"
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

// Callbacks for menu integration (cross-platform)
namespace mplug::app
{
inline std::function<void()>& getPreferencesCallback()
{
  static std::function<void()> callback;
  return callback;
}

inline std::function<void()>& getScreenshotCallback()
{
  static std::function<void()> callback;
  return callback;
}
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

// Helper class to handle Screenshot menu action
@interface MPlugScreenshotHandler : NSObject
+ (instancetype)sharedHandler;
- (void)takeScreenshot:(id)sender;
@end

@implementation MPlugScreenshotHandler

+ (instancetype)sharedHandler
{
  static MPlugScreenshotHandler* instance = nil;
  static dispatch_once_t onceToken;
  dispatch_once(&onceToken, ^{
    instance = [[MPlugScreenshotHandler alloc] init];
  });
  return instance;
}

- (void)takeScreenshot:(id)sender
{
  (void)sender;
  auto& callback = mplug::app::getScreenshotCallback();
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

    // Create Debug menu
    NSMenuItem* debugMenuItem = [[NSMenuItem alloc] init];
    [menuBar addItem:debugMenuItem];

    NSMenu* debugMenu = [[NSMenu alloc] initWithTitle:@"Debug"];
    [debugMenuItem setSubmenu:debugMenu];

    // Add "Take Screenshot" item (Ctrl+Shift+S)
    NSMenuItem* screenshotItem = [debugMenu addItemWithTitle:@"Take Screenshot"
                                                      action:@selector(takeScreenshot:)
                                               keyEquivalent:@"s"];
    [screenshotItem setKeyEquivalentModifierMask:NSEventModifierFlagControl | NSEventModifierFlagShift];
    [screenshotItem setTarget:[MPlugScreenshotHandler sharedHandler]];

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
  using Sample = SampleTypeOf<PluginType>;

public:
  struct Options
  {
    uint32_t sampleRate = 0;
    uint32_t blockSize = 256;
    std::string inputDevice;
    std::string outputDevice;
    bool headless = false;
    std::vector<std::pair<std::size_t, double>> initialParameters;
    std::string screenshotPath;  // Path for CLI screenshot mode
    int screenshotDelayMs = 500; // Delay before capture to allow UI to render
  };

  struct MidiSettings
  {
    std::string inputDevice;   // Empty = all devices
    std::string outputDevice;  // Empty = all devices
  };

  explicit AppAdapter(const Options& options, const MidiSettings& midiSettings = {})
    : mOptions(options)
    , mMidiSettings(midiSettings)
  {
    MPLUG_RTSAN_INIT();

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
    mCurrentSettings.midiInputDevice = mMidiSettings.inputDevice;
    mCurrentSettings.midiOutputDevice = mMidiSettings.outputDevice;

    // Open MIDI devices via libremidi
    if constexpr (processesMidi<PluginType>())
    {
      mMidiManager.openInput(mMidiSettings.inputDevice);
    }

    if constexpr (generatesMidi<PluginType>())
    {
      mMidiManager.openOutput(mMidiSettings.outputDevice);
    }

    // Register preferences callback
    getPreferencesCallback() = [this]()
    {
      showPreferences();
    };

    // Register screenshot callback
    getScreenshotCallback() = [this]()
    {
      captureScreenshot();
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
    mUiMidiEventQueue.reset(256);
    mMidiDisplayQueue.reset(256);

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
    getScreenshotCallback() = nullptr;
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

  // Run without audio I/O (for screenshot mode)
  int runNoIO()
  {
    // Register screenshot callback
    getScreenshotCallback() = [this]()
    {
      captureScreenshot();
    };

    // Prepare plugin with default settings (no actual audio processing)
    mPlugin.prepare(48000.0, 512);

    // Initialize parameter change queue
    mParameterChangeQueue.reset(1024);
    mUiMidiEventQueue.reset(256);
    mMidiDisplayQueue.reset(256);

    mRunning.store(true);

    // Create and show window
    createWindow();

    // Cleanup
    getScreenshotCallback() = nullptr;
    mPlugin.reset();

    return 0;
  }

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
    // Collect MIDI events from libremidi for this block
    mMidiEventsForBlock.clear();

    if constexpr (processesMidi<PluginType>())
    {
      MidiEvent event;

      while (mMidiManager.popMidiEvent(event))
      {
        mMidiEventsForBlock.push_back(event);
      }
    }
  }

  void processSubBlock(const choc::audio::AudioMIDIBlockDispatcher::Block& block, bool replaceOutput) override
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

    const auto frameCount = block.audioOutput.getNumFrames();

    // Process pending parameter changes from UI
    ParameterChange change;
    while (mParameterChangeQueue.pop(change))
    {
      mPlugin.setParameterValue(change.index, change.value);
    }

    // Convert libremidi UMP events to mplug::MidiEvent format
    mPluginMidiEvents.clear();

    if constexpr (processesMidi<PluginType>())
    {
      for (const auto& event : mMidiEventsForBlock)
      {
        const auto& ump = event.message;
        auto type = ump.get_type();

        // Handle MIDI 1.0 channel voice messages (converted to UMP by libremidi)
        if (type == libremidi::midi2::message_type::MIDI_1_CHANNEL)
        {
          uint8_t status = ump.get_status_code();
          uint8_t note = (ump.data[0] >> 8) & 0x7F;
          uint8_t velocity = ump.data[0] & 0x7F;
          uint8_t channel = ump.get_channel_0_15();

          // Note On (0x90) with velocity > 0
          if (status == 0x90 && velocity > 0)
          {
            auto event = mplug::MidiEvent::noteOn(channel, note, velocity / 127.0f);
            mPluginMidiEvents.push_back(event);
            mMidiDisplayQueue.push(event);  // Forward to UI for keyboard visualization
          }
          // Note Off (0x80) or Note On with velocity 0
          else if (status == 0x80 || (status == 0x90 && velocity == 0))
          {
            auto event = mplug::MidiEvent::noteOff(channel, note, velocity / 127.0f);
            mPluginMidiEvents.push_back(event);
            mMidiDisplayQueue.push(event);  // Forward to UI for keyboard visualization
          }
          // Control Change (0xB0)
          else if (status == 0xB0)
          {
            uint8_t cc = note;  // CC number is in the same position as note
            uint8_t value = velocity;
            mPluginMidiEvents.push_back(mplug::MidiEvent::controlChange(channel, cc, value / 127.0f));
          }
          // Pitch Bend (0xE0)
          else if (status == 0xE0)
          {
            // Pitch bend is 14-bit: LSB in note position, MSB in velocity position
            int pitchBend = (velocity << 7) | note;
            float normalizedBend = (pitchBend - 8192) / 8192.0f;  // -1.0 to 1.0
            mPluginMidiEvents.push_back(mplug::MidiEvent::pitchBendEvent(channel, normalizedBend));
          }
        }
      }

      // Also process UI-triggered MIDI events (virtual keyboard)
      mplug::MidiEvent uiEvent;
      while (mUiMidiEventQueue.pop(uiEvent))
      {
        mPluginMidiEvents.push_back(uiEvent);
      }
    }

    // Build input/output channel pointers from CHOC float buffers
    const auto inputChannels = std::min(
        static_cast<std::size_t>(block.audioInput.getNumChannels()),
        static_cast<std::size_t>(totalInputChannels<PluginType>()));
    const auto outputChannels = std::min(
        static_cast<std::size_t>(block.audioOutput.getNumChannels()),
        static_cast<std::size_t>(totalOutputChannels<PluginType>()));
    const auto pluginInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto pluginOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());

    if constexpr (std::is_same_v<Sample, float>)
    {
      // Float plugin — zero-copy path
      for (std::size_t ch = 0; ch < inputChannels; ++ch)
        mInputChannelPointers[ch] = block.audioInput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
      for (std::size_t ch = inputChannels; ch < pluginInputChannels; ++ch)
        mInputChannelPointers[ch] = mSilenceBuffer.data();

      for (std::size_t ch = 0; ch < outputChannels; ++ch)
        mOutputChannelPointers[ch] = block.audioOutput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
      for (std::size_t ch = outputChannels; ch < pluginOutputChannels; ++ch)
        mOutputChannelPointers[ch] = mDiscardBuffer.data();

      auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const float* const*>(mInputChannelPointers.data()),
          static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
          frameCount);

      auto outputView = choc::buffer::createChannelArrayView(
          mOutputChannelPointers.data(),
          static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
          frameCount);

      if (replaceOutput)
        outputView.clear();

      if constexpr (hasMidiProcess<PluginType>())
        mPlugin.process(inputView, outputView, mplug::MidiEventsView{mPluginMidiEvents});
      else
        mPlugin.process(inputView, outputView);
    }
    else
    {
      // Double plugin — convert float→double, process, convert double→float
      const auto frames = static_cast<std::size_t>(frameCount);

      mConvInputBuffer.resize(pluginInputChannels * frames);
      mConvOutputBuffer.resize(pluginOutputChannels * frames);
      mConvInputPointers.resize(pluginInputChannels);
      mConvOutputPointers.resize(pluginOutputChannels);

      for (std::size_t ch = 0; ch < inputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        const auto* src = block.audioInput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
        for (std::size_t i = 0; i < frames; ++i)
          dst[i] = static_cast<Sample>(src[i]);
      }
      for (std::size_t ch = inputChannels; ch < pluginInputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      for (std::size_t ch = 0; ch < pluginOutputChannels; ++ch)
      {
        auto* dst = mConvOutputBuffer.data() + ch * frames;
        mConvOutputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const Sample* const*>(mConvInputPointers.data()),
          static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount));

      auto outputView = choc::buffer::createChannelArrayView(
          mConvOutputPointers.data(),
          static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount));

      if constexpr (hasMidiProcess<PluginType>())
        mPlugin.process(inputView, outputView, mplug::MidiEventsView{mPluginMidiEvents});
      else
        mPlugin.process(inputView, outputView);

      // Convert double output back to float
      for (std::size_t ch = 0; ch < outputChannels; ++ch)
      {
        const auto* src = mConvOutputBuffer.data() + ch * frames;
        auto* out = block.audioOutput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
        for (std::size_t i = 0; i < frames; ++i)
          out[i] = static_cast<float>(src[i]);
      }
    }

    // Send the plugin's generated MIDI to the selected MIDI output device
    if constexpr (generatesMidi<PluginType>())
    {
      for (const auto& event : mPlugin.midiOutput())
      {
        const auto bytes = mplug::toMidiBytes(event);
        if (bytes.size > 0)
        {
          mMidiManager.sendMessage(bytes.data.data(), bytes.size);
        }
      }
    }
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
    // Calculate height based on parameters + keyboard for instruments
    constexpr bool isInstrument = PluginType::inputBusCount() == 0 && processesMidi<PluginType>();
    constexpr int parameterHeight = 50;  // Height per parameter row
    constexpr int keyboardHeight = 180;  // Virtual keyboard section
    constexpr int headerPadding = 60;    // Title and padding
    constexpr int paramCount = static_cast<int>(PluginType::parameterCount());
    const int defaultHeight = headerPadding + (paramCount * parameterHeight) + (isInstrument ? keyboardHeight : 0);

    if constexpr (hasEditor<PluginType>())
    {
      createNativeEditorWindow();
    }
    else
    {
      createWebViewWindow(defaultWidth, defaultHeight);
    }

#if defined(_WIN32)
    // Preferences need an audio player, which the no-I/O mode does not have
    ApplicationMenuCallbacks menuCallbacks;
    if (mAudioPlayer)
    {
      menuCallbacks.showPreferences = [this]()
      {
        showPreferences();
      };
    }
    menuCallbacks.takeScreenshot = [this]()
    {
      captureScreenshot();
    };
    installApplicationMenu(mWindow->getWindowHandle(), std::string(PluginType::name()).c_str(), std::move(menuCallbacks));
#endif

    // If CLI screenshot mode, capture after delay and exit
    if (!mOptions.screenshotPath.empty())
    {
      choc::messageloop::setTimeout(
          static_cast<uint32_t>(mOptions.screenshotDelayMs),
          [this]()
          {
            captureScreenshot();
          });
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
    // Header: body padding (24) + h1 (~24 + margin 24) + bottom padding (24) = ~96
    // Each param: padding (28) + name (~26) + slider row (~18) + gap (12) = ~84
    const auto paramCount = PluginType::parameterCount();
    const int paramHeight = 84;
    const int headerHeight = 96;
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

    // Create WebView. A WebView cannot be used until it reports that it is ready, which happens
    // during construction on macOS and Linux but later, on the message thread, on Windows.
    choc::ui::WebView::Options webViewOptions;
    webViewOptions.enableDebugMode = false;
    webViewOptions.webviewIsReady = [this](choc::ui::WebView& webView)
    {
      setupWebView(webView);
    };

    mWebView = std::make_unique<choc::ui::WebView>(webViewOptions);

    // Embed WebView in window
    mWindow->setContent(mWebView->getViewHandle());

    mWindow->setVisible(true);
    mWindow->toFront();

    // Start MIDI display update timer for instruments
    if constexpr (PluginType::inputBusCount() == 0 && processesMidi<PluginType>())
    {
      startMidiDisplayTimer();
    }
  }

  // Binds the native functions and loads the generated UI. Called once the WebView is ready;
  // this can be during its construction, so the view is passed in rather than read from mWebView.
  void setupWebView(choc::ui::WebView& webView)
  {
    // Bind setParameter function for JavaScript to call
    webView.bind("setParameter", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() >= 2)
      {
        auto index = static_cast<std::size_t>(args[0].getInt64());

        // Handle value - could be int or float from JavaScript
        double value = 0.0;
        if (args[1].isFloat())
        {
          value = args[1].getFloat64();
        }
        else if (args[1].isInt())
        {
          value = static_cast<double>(args[1].getInt64());
        }
        else
        {
          // Try to get as float anyway (choc may auto-convert)
          value = args[1].getFloat64();
        }

        if (index < PluginType::parameterCount())
        {
          mParameterChangeQueue.push({index, value});
        }
      }
      return {};
    });

    // Bind MIDI functions for virtual keyboard (instruments only)
    if constexpr (PluginType::inputBusCount() == 0 && processesMidi<PluginType>())
    {
      webView.bind("sendMidiNoteOn", [this](const choc::value::ValueView& args) -> choc::value::Value
      {
        if (args.isArray() && args.size() >= 3)
        {
          auto channel = static_cast<uint8_t>(args[0].getInt64());
          auto note = static_cast<uint8_t>(args[1].getInt64());
          auto velocity = static_cast<float>(args[2].getFloat64());
          mUiMidiEventQueue.push(mplug::MidiEvent::noteOn(channel, note, velocity));
        }
        return {};
      });

      webView.bind("sendMidiNoteOff", [this](const choc::value::ValueView& args) -> choc::value::Value
      {
        if (args.isArray() && args.size() >= 2)
        {
          auto channel = static_cast<uint8_t>(args[0].getInt64());
          auto note = static_cast<uint8_t>(args[1].getInt64());
          mUiMidiEventQueue.push(mplug::MidiEvent::noteOff(channel, note));
        }
        return {};
      });
    }

    std::string startupScript = parameterDisplayScript();

#if defined(_WIN32)
    // Menu shortcuts. The WebView takes key presses while it has focus, so the page forwards
    // them. The action is posted so that it runs outside the WebView's own callback.
    webView.bind("runMenuShortcut", [this](const choc::value::ValueView& args) -> choc::value::Value
    {
      if (args.isArray() && args.size() >= 1 && args[0].isString())
      {
        choc::messageloop::postMessage([this, name = std::string(args[0].getString())]()
        {
          if (name == "preferences")
          {
            showPreferences();
          }
          else if (name == "screenshot")
          {
            captureScreenshot();
          }
        });
      }
      return {};
    });

    startupScript += R"(
    document.addEventListener('keydown', function(e) {
      if (e.ctrlKey && !e.shiftKey && e.key === ',') {
        e.preventDefault();
        runMenuShortcut('preferences');
      } else if (e.ctrlKey && e.shiftKey && e.key.toLowerCase() === 's') {
        e.preventDefault();
        runMenuShortcut('screenshot');
      }
    });
    )";
#endif

    // Set HTML content, with a startup script that shows the current parameter values
    webView.setHTML(generateAutoUI<PluginType>(startupScript));
  }

  void startMidiDisplayTimer()
  {
    // Poll every 16ms (~60fps) for responsive keyboard visualization
    mMidiDisplayTimer = choc::messageloop::Timer(16, [this]()
    {
      if (!mWebView || !mRunning.load())
        return false;

      mplug::MidiEvent event;
      while (mMidiDisplayQueue.pop(event))
      {
        if (event.type == mplug::MidiEvent::Type::NoteOn && event.note.velocity > 0)
        {
          mWebView->evaluateJavascript("externalNoteOn(" + std::to_string(event.note.note) + ")");
        }
        else if (event.type == mplug::MidiEvent::Type::NoteOff ||
                 (event.type == mplug::MidiEvent::Type::NoteOn && event.note.velocity == 0))
        {
          mWebView->evaluateJavascript("externalNoteOff(" + std::to_string(event.note.note) + ")");
        }
      }
      return true;  // Keep timer running
    });
  }

  // JavaScript that updates every control in the generated UI to the plugin's current parameter values
  std::string parameterDisplayScript() const
  {
    std::ostringstream script;
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      auto info = PluginType::parameterInfo(i);
      auto value = mPlugin.getParameterValue(i);
      auto formatted = formatParameterValue<PluginType>(info, value);
      script << "updateDisplay(" << i << ", " << value << ", '" << formatted << "');\n";
    }

    return script.str();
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
    const int height = 370;

    mPreferencesWindow = std::make_unique<choc::ui::DesktopWindow>(choc::ui::Bounds{100, 100, width, height});
    mPreferencesWindow->setWindowTitle("Audio/MIDI Settings");
    mPreferencesWindow->setResizable(false);
    mPreferencesWindow->centreWithSize(width, height);

    mPreferencesWindow->windowClosed = [this]()
    {
      mPreferencesWebView.reset();
      mPreferencesWindow.reset();
    };

    // Create WebView for preferences (see createWebViewWindow for why setup is deferred)
    choc::ui::WebView::Options webViewOptions;
    webViewOptions.enableDebugMode = false;
    webViewOptions.webviewIsReady = [this](choc::ui::WebView& webView)
    {
      setupPreferencesWebView(webView);
    };

    mPreferencesWebView = std::make_unique<choc::ui::WebView>(webViewOptions);

    // Embed WebView in window
    mPreferencesWindow->setContent(mPreferencesWebView->getViewHandle());

    mPreferencesWindow->setVisible(true);
    mPreferencesWindow->toFront();
  }

  void setupPreferencesWebView(choc::ui::WebView& webView)
  {
    // Bind JavaScript functions
    webView.bind("applyAudioSettings", [this](const choc::value::ValueView& args) -> choc::value::Value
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
        newSettings.midiInputDevice = std::string(settings["midiInputDevice"].getString());
        newSettings.midiOutputDevice = std::string(settings["midiOutputDevice"].getString());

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

    webView.bind("closePreferencesWindow", [this](const choc::value::ValueView&) -> choc::value::Value
    {
      // Close the preferences window on the next message loop iteration
      choc::messageloop::postMessage([this]()
      {
        mPreferencesWebView.reset();
        mPreferencesWindow.reset();
      });
      return {};
    });

    webView.bind("openAudioMidiSetup", [](const choc::value::ValueView&) -> choc::value::Value
    {
#if defined(__APPLE__)
      // Path changed in macOS 12 (Monterey)
      if (@available(macOS 12.0, *))
        system("open \"/System/Applications/Utilities/Audio MIDI Setup.app\"");
      else
        system("open \"/Applications/Utilities/Audio MIDI Setup.app\"");
#elif defined(_WIN32)
      system("control mmsys.cpl");
#endif
      return {};
    });

    // Generate and set HTML content
    auto html = generatePreferencesUI(*mAudioPlayer, mMidiManager, mCurrentSettings,
        totalInputChannels<PluginType>() > 0, processesMidi<PluginType>(), generatesMidi<PluginType>());
    webView.setHTML(html);
  }

  void captureScreenshot()
  {
    if (!mWindow)
      return;

    // Determine output path and format
    CaptureFormat format = CaptureFormat::JPEG;
    std::string path = mOptions.screenshotPath;

    if (path.empty())
    {
      path = generateScreenshotPath(std::string(PluginType::name()).c_str(), format);
    }
    else
    {
      // Detect format from extension
      if (path.size() > 4 && path.substr(path.size() - 4) == ".png")
      {
        format = CaptureFormat::PNG;
      }
    }

    // Capture options: JPEG at 50% scale for fast upload/analysis
    CaptureOptions options;
    options.format = format;
    options.scale = 0.5f;
    options.jpegQuality = 0.8f;

    auto result = captureWindow(mWindow->getWindowHandle(), path, options);

    if (result.success)
    {
      if (mOptions.screenshotPath.empty())
      {
        // Interactive mode - show message
        std::cout << "Screenshot saved: " << result.outputPath << "\n";

        // Open the file in the default viewer
#if defined(__APPLE__)
        std::string cmd = "open \"" + result.outputPath + "\"";
        system(cmd.c_str());
#elif defined(_WIN32)
        std::string cmd = "start \"\" \"" + result.outputPath + "\"";
        system(cmd.c_str());
#endif
      }
      else
      {
        // CLI mode - print path and exit
        std::cout << result.outputPath << "\n";
        stop();
      }
    }
    else
    {
      std::cerr << "Screenshot failed: " << result.errorMessage << "\n";
      if (!mOptions.screenshotPath.empty())
      {
        stop();  // Exit on CLI screenshot failure
      }
    }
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

  // MIDI manager (libremidi)
  MidiManager mMidiManager;
  MidiSettings mMidiSettings;
  std::vector<MidiEvent> mMidiEventsForBlock;
  std::vector<mplug::MidiEvent> mPluginMidiEvents;  // Converted events for plugin process()

  // Audio processing buffers
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
  std::vector<float> mSilenceBuffer;
  std::vector<float> mDiscardBuffer;

  // Conversion buffers for double plugins (CHOC audio device provides float only)
  std::vector<Sample> mConvInputBuffer;
  std::vector<Sample> mConvOutputBuffer;
  std::vector<const Sample*> mConvInputPointers;
  std::vector<Sample*> mConvOutputPointers;

  // Parameter change queue (UI thread -> audio thread)
  choc::fifo::SingleReaderSingleWriterFIFO<ParameterChange> mParameterChangeQueue;

  // UI MIDI event queue (UI thread -> audio thread) for virtual keyboard
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::MidiEvent> mUiMidiEventQueue;

  // MIDI display queue (audio thread -> UI thread) for keyboard visualization
  choc::fifo::SingleReaderSingleWriterFIFO<mplug::MidiEvent> mMidiDisplayQueue;
  choc::messageloop::Timer mMidiDisplayTimer;
};

} // namespace mplug::app
