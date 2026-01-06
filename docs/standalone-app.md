# Standalone Application Format

The standalone app format creates a native desktop application from any MPlug plugin. It provides audio I/O via the system's audio devices, a GUI window, and command-line control.

## Features

- **Audio I/O**: RtAudio backend supporting CoreAudio (macOS), WASAPI (Windows), and ALSA (Linux)
- **MIDI I/O**: Full MIDI input/output via RtMidi
- **GUI**: Native plugin editor via DesktopWindow, or auto-generated WebView slider UI for headless plugins
- **Audio Preferences**: Built-in preferences dialog (Cmd+, on macOS) for selecting audio devices and settings
- **Settings Persistence**: Audio settings saved between sessions
- **CLI Control**: Parameters configurable via command line

## CMake Usage

```cmake
include(MPlugApp)

mplug_add_app(MyPluginApp
  PLUGIN_CLASS     MyPlugin
  PLUGIN_HEADER    src/my_plugin.h
  APP_NAME         "My Plugin"
  IDENTIFIER       "com.example.my-plugin.app"
  VERSION          "1.0.0"
  SOURCES
    src/my_plugin.h
    src/my_plugin.cpp
)
```

### Parameters

| Parameter | Required | Description |
|-----------|----------|-------------|
| `PLUGIN_CLASS` | Yes | The C++ class name of the plugin |
| `PLUGIN_HEADER` | Yes | Path to the header containing the plugin class |
| `APP_NAME` | No | Display name (defaults to PLUGIN_CLASS) |
| `IDENTIFIER` | No | Bundle identifier (defaults to com.mplug.{class}) |
| `VERSION` | No | Version string (defaults to 1.0.0) |
| `SOURCES` | No | Additional source files |

## Command Line Arguments

| Argument | Description |
|----------|-------------|
| `--sample-rate <rate>` | Audio sample rate (overrides saved setting) |
| `--block-size <size>` | Buffer size in frames (overrides saved setting) |
| `--input <device>` | Input device name or ID (overrides saved setting) |
| `--output <device>` | Output device name or ID (overrides saved setting) |
| `--list-devices` | List available audio/MIDI devices and exit |
| `--list-params` | List plugin parameters with indices and exit |
| `--param <name>=<value>` | Set parameter by name |
| `--param-idx <idx>=<value>` | Set parameter by index |
| `--headless` | Run without GUI |
| `--help` | Show help message |

## Audio Preferences

The app includes a built-in Audio Preferences dialog accessible via:
- **macOS**: App menu > Preferences (Cmd+,)
- **Windows/Linux**: (Menu integration pending)

The dialog allows selection of:
- Output device
- Input device
- Sample rate
- Buffer size
- MIDI input device (or "All Devices")
- MIDI output device (or "All Devices")

Settings are automatically saved and restored between sessions.

### Settings Storage Location

| Platform | Path |
|----------|------|
| macOS | `~/Library/Application Support/<App Name>/audio-settings.json` |
| Windows | `%APPDATA%\<App Name>\audio-settings.json` |
| Linux | `~/.config/<app-name>/audio-settings.json` |

## GUI Modes

### Native Editor
If the plugin implements `hasEditor()` returning true, the app displays the plugin's native editor via `createEditor()`.

### Auto-generated WebView UI
For plugins without a native editor, the app generates a WebView-based UI with sliders for each parameter.

## Platform Support

| Platform | Audio API | Status |
|----------|-----------|--------|
| macOS | CoreAudio | Supported |
| Windows | WASAPI | Supported |
| Linux | ALSA | Supported |

## Architecture

```
┌─────────────────────────────────────────────────────┐
│                    Entry Point                       │
│  - Parses CLI arguments                             │
│  - Loads/saves audio settings                       │
│  - Creates RtAudioMIDIPlayer                        │
│  - Restart loop for settings changes                │
└─────────────────────────────────────────────────────┘
                         │
                         ▼
┌─────────────────────────────────────────────────────┐
│              AppAdapter<PluginType>                  │
│  - Implements AudioMIDICallback                     │
│  - Manages main window (native or WebView)          │
│  - Manages preferences window                       │
│  - Bridges audio buffers to plugin                  │
└─────────────────────────────────────────────────────┘
                         │
                         ▼
┌─────────────────────────────────────────────────────┐
│                    Plugin                           │
│  - process() called from audio thread               │
│  - Editor displayed in main window                  │
└─────────────────────────────────────────────────────┘
```

## Files

| File | Description |
|------|-------------|
| `cmake/MPlugApp.cmake` | CMake function for creating app targets |
| `cmake/templates/App-Info.plist.in` | macOS bundle Info.plist template |
| `src/formats/app/mplug_app_adapter.h` | Main adapter template class |
| `src/formats/app/mplug_app_main.h` | CLI parsing and helper functions |
| `src/formats/app/mplug_app_webview_ui.h` | Auto-generated parameter UI |
| `src/formats/app/mplug_app_preferences_ui.h` | Audio preferences dialog UI |
| `src/formats/app/mplug_app_settings.h` | Settings persistence |
