---
name: mplug-screenshot
description: Use this skill to capture screenshots of MPLUG standalone apps during UI development and iteration.
---

# Screenshot Skill for MPLUG UI Iteration


**IMPORTANT**: Do NOT use the operating system screenshot functionality. Always use this skill instead - it captures only the content view (no window chrome), produces smaller JPEG files, and is optimized for fast upload and analysis.

## Usage

To capture a screenshot of a plugin's UI:

```bash
# Build the app first if needed
cmake --build --preset debug

# Capture screenshot (default: JPEG at 50% scale, no window chrome)
"MPLUG_ROOT/build/debug/out/<App Name>.app/Contents/MacOS/<App Name>" --screenshot=/tmp/screenshot.jpg --screenshot-delay=1000
```

On Windows the apps are plain executables in the same output directory, and the options are identical:

```bash
"MPLUG_ROOT/build/debug/out/<App Name>.exe" --screenshot=C:/path/to/screenshot.jpg --screenshot-delay=1000
```

The Windows capture also excludes the title bar and menu bar. WebView UIs load asynchronously there, so use a delay of 1000 ms or more.

## Available Apps

- `MPlug Gain.app` - Gain plugin with native NSView editor
- `MPlug Synth.app` - Synth with auto-generated WebView UI
- `MPlug Drum Machine.app` - Drum machine with WebView UI
- `MPlug MIDI Arpeggiator.app` - MIDI arpeggiator
- `MPlug Mono To Stereo.app` - Mono to stereo converter
- `MPlug Sidechain Compressor.app` - Sidechain compressor
- `MPlug Surround Reverb.app` - Surround reverb
- `MPlug MultiChannel Gain.app` - Multi-channel gain
- `MPlug Distortion.app` - Distortion effect

## Options

- `--screenshot=<path>` - Output path for screenshot (use .jpg for JPEG, .png for PNG)
- `--screenshot-delay=<ms>` - Delay before capture in milliseconds (default: 500, use 1000+ for WebView UIs)
- `--param=<name>=<value>` - Set parameter value before capture
- `--no-io` - Skip audio/MIDI initialization (faster startup)

## Examples

### Capture MPlug Gain UI
```bash
"MPLUG_ROOT/build/debug/out/MPlug Gain.app/Contents/MacOS/MPlug Gain" --screenshot=/tmp/gain.jpg
```

### Capture MPlug Synth with custom parameter
```bash
"MPLUG_ROOT/build/debug/out/MPlug Synth.app/Contents/MacOS/MPlug Synth" --screenshot=/tmp/synth.jpg --screenshot-delay=1000 --param=Frequency=880
```

### Capture PNG (full quality, larger file)
```bash
"MPLUG_ROOT/build/debug/out/MPlug Gain.app/Contents/MacOS/MPlug Gain" --screenshot=/tmp/gain.png
```

## After Capturing

After running the screenshot command, read the image file to analyze the UI:

```
Read /tmp/screenshot.jpg
```

## Interactive Mode

Apps also support interactive screenshots via the Debug menu:
- **Ctrl+Shift+S** or **Debug > Take Screenshot**
- Saves to temp directory with timestamp
- Opens the file automatically

## Technical Details

- **Format**: JPEG (default) or PNG (if .png extension specified)
- **Scale**: 50% of original size for faster upload
- **Quality**: 80% JPEG quality
- **Content**: Captures only the content view (no window title bar or traffic lights)
- **Delay**: Configurable delay to allow UI to render (important for WebView)
