# Deploy Skill

Deploy built plugins to the system plugin directories so DAWs can discover them.

## Overview

DAWs only scan specific system directories for plugins. This skill creates symlinks from the build output to the standard plugin locations, allowing you to test plugins in DAWs without copying files after each build.

## Usage

When the user asks to deploy a plugin or make it available in a DAW, create symlinks to the appropriate system directories.

## Plugin Locations (macOS)

| Format | System Directory |
|--------|------------------|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/` |
| AudioUnit v2 | `~/Library/Audio/Plug-Ins/Components/` |
| CLAP | `~/Library/Audio/Plug-Ins/CLAP/` |

## Symlink Commands

```bash
# VST3
ln -sf "/Users/oli/Dev/MyPlug/build/debug/out/<PluginName>.vst3" ~/Library/Audio/Plug-Ins/VST3/

# AudioUnit v2
ln -sf "/Users/oli/Dev/MyPlug/build/debug/out/<PluginName>.component" ~/Library/Audio/Plug-Ins/Components/

# CLAP
ln -sf "/Users/oli/Dev/MyPlug/build/debug/out/<PluginName>.clap" ~/Library/Audio/Plug-Ins/CLAP/
```

## After Deploying

Different formats require different steps to be recognized:

- **VST3**: Most DAWs find plugins on next rescan or restart
- **AudioUnit**: Run `killall -9 AudioComponentRegistrar` to force macOS to re-scan
- **CLAP**: Most DAWs find plugins on next rescan or restart

### DAW-Specific Notes

- **Reaper**: Options → Preferences → Plug-ins → VST → Re-scan
- **Logic Pro**: Restart Logic or use AU Manager to rescan
- **Ableton Live**: Restart Ableton to detect new plugins

## Release vs Debug

For release testing, use the release build output:

```bash
ln -sf "/Users/oli/Dev/MyPlug/build/release/out/<PluginName>.vst3" ~/Library/Audio/Plug-Ins/VST3/
```
