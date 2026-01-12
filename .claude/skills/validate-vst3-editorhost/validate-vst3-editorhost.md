---
name: validate-vst3-editorhost
description: Use this skill to check VST3 plugins load their UI and that it looks correct
---
# VST3 EditorHost Skill

Use this skill to test VST3 plugin UIs with the Steinberg EditorHost application.

## Overview

The EditorHost is a minimal VST3 host that loads a plugin and displays its editor UI. It's useful for:
- Testing that the plugin UI loads correctly
- Verifying editor lifecycle (open/close/resize)
- Debugging UI issues without a full DAW

## Usage

```bash
# Basic usage - load plugin and show UI
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost /path/to/plugin.vst3

# With component handler (tests host callbacks)
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost --componentHandler /path/to/plugin.vst3

# Open second window (tests multiple editor instances)
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost --secondWindow /path/to/plugin.vst3

# Specify a particular effect class by UID
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost --uid "ABCD1234..." /path/to/plugin.vst3
```

## Examples

### Test MPlugGain VST3 UI
```bash
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost MPLUG_ROOT/build/debug/out/MPlugGain.vst3
```

### Test FaustEffect VST3 UI
```bash
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost MPLUG_ROOT/build/debug/out/FaustEffect.vst3
```

### Test with Component Handler
```bash
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/editorhost.app/Contents/MacOS/editorhost --componentHandler MPLUG_ROOT/build/debug/out/MPlugGain.vst3
```

## Building EditorHost

If the editorhost isn't built yet:

```bash
cd MPLUG_ROOT/modules/vst3sdk
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target editorhost
```

## Troubleshooting

### Plugin doesn't load
- Check the plugin path is correct
- Verify the plugin passes `validator` tests first
- Check Console.app for crash logs or error messages

### UI doesn't appear
- The plugin might not have an editor (`hasEditor()` returns false)
- Check if `createEditor()` is returning a valid view
- Look for errors in Console.app

### UI appears but is blank/wrong size
- Check `defaultEditorSize()` returns valid dimensions
- For WebView UIs, check the HTML content is being set correctly
- Try with `--secondWindow` to see if the issue is with first-time setup

## Related

- Use `validator` to test plugin functionality: `MPLUG_ROOT/modules/vst3sdk/build/bin/Release/validator /path/to/plugin.vst3`
- Use `auval` for AudioUnit validation: `auval -v aufx <subtype> <manufacturer>`
