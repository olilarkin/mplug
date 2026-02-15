# DAW-Specific Debug Tips

## Reaper

**Supported formats**: VST3, CLAP, AU, AAX (with extension)

**Plugin scanning**:
- Options → Preferences → Plug-ins → VST → Re-scan
- Options → Preferences → Plug-ins → CLAP → Re-scan
- Hold Shift while launching Reaper to clear plugin cache

**Debug features**:
- Right-click plugin in FX chain → "Show plugin info" for load diagnostics
- Right-click plugin → "Run as" → choose between native/bridged/sandbox modes
- Options → Preferences → Plug-ins → Compatibility → "Enable verbose plugin loading log"
- Reaper console (View → Show Console) shows plugin scan and load messages

**Plugin crash behavior**:
- Reaper isolates crashed plugins and shows a "crashed" indicator in the FX chain
- Re-opening the FX window offers to retry loading the plugin
- Check `reaper.log` or the console for details

**Unsigned debug build**:
- Available from https://www.reaper.fm/download.php under "Older builds / Other packages"
- Required for lldb attachment without SIP workarounds
- Keep a separate Reaper install just for debugging

**Resource path**:
- macOS: `~/Library/Application Support/REAPER/`
- Config: `reaper.ini`

## Logic Pro

**Supported formats**: AudioUnit only

**AU Manager**:
- Logic Pro → Settings → Plug-in Manager (or AU Manager in older versions)
- Shows validation status for each AU plugin
- Can re-validate individual plugins
- Red = failed validation, Green = passed

**Force AU rescan**:
```bash
killall -9 AudioComponentRegistrar
```

**System log for AU issues**:
```bash
log show --last 5m --predicate 'process == "AudioComponentRegistrar"' --style compact
log show --last 5m --predicate 'process == "Logic Pro"' --style compact
```

**Plugin crash behavior**:
- Logic shows "An Audio Unit plugin failed to load" dialog
- Check Console.app → filter by "Logic" or "AudioComponentRegistrar"
- Logic sandboxes AU plugins — crashes are isolated

**AU validation from command line**:
```bash
auval -v aumu <subtype> <manufacturer>   # instruments
auval -v aufx <subtype> <manufacturer>   # effects
```

**Debug considerations**:
- Logic is codesigned with hardened runtime — lldb attachment requires SIP workaround or re-signing
- Test with `auval` first — if it passes auval, Logic will usually load it

## Ableton Live

**Supported formats**: VST3, AU

**Plugin scanning**:
- Preferences → Plug-ins → Rescan
- Ableton maintains its own plugin database; delete it to force full rescan:
  ```bash
  rm ~/Library/Preferences/Ableton/Live*/CrashRecoveryInfo.cfg
  ```

**Debug features**:
- Ableton's Log.txt: `~/Library/Preferences/Ableton/Live <version>/Log.txt`
- Plugin crash protection: Ableton marks plugins that crash on load and skips them on next scan
- To un-blacklist: delete `CrashDB.cfg` in the Ableton preferences directory

**Plugin crash behavior**:
- Ableton greys out crashed plugins in the browser
- "This plug-in could not be loaded" message in the device chain
- Check Log.txt for details

**Debug considerations**:
- Ableton is codesigned — requires SIP workaround for lldb
- AU plugins go through AudioComponentRegistrar validation first
- VST3 plugins are loaded directly

## Bitwig Studio

**Supported formats**: VST3, CLAP

**Plugin scanning**:
- Settings → Plug-ins → Rescan
- Bitwig runs plugins in a separate "plug-in host" process

**Debug features**:
- Separate process per plugin: attach lldb to the plugin host process, not Bitwig itself:
  ```bash
  pgrep -l PluginHost    # Find Bitwig's plugin host process
  lldb -p <PID>          # Attach to the plugin host
  ```
- Bitwig's log directory: `~/Library/Application Support/Bitwig/log/`

**Plugin crash behavior**:
- Bitwig's separate process model means plugin crashes don't take down the DAW
- Plugin shows as "crashed" and can be reloaded
- Check `studio.log` in the log directory

**Debug considerations**:
- Since plugins run in a separate process, attach to `PluginHost`, not `Bitwig Studio`
- Bitwig's CLAP support is excellent — test CLAP format here

## Pro Tools

**Supported formats**: AAX only

**Plugin scanning**:
- Pro Tools scans on startup
- Hold Option during startup to clear plugin cache
- Plugin locations: `/Library/Application Support/Avid/Audio/Plug-Ins/`

**Debug features**:
- Avid DigiShell validates AAX plugins at load time
- Pro Tools logs: `/Users/<user>/Library/Logs/Pro Tools/`
- Use the AAX DigiTrace facility for detailed plugin diagnostics

**Plugin crash behavior**:
- Pro Tools marks crashed plugins as "inactive"
- Check DiagnosticReports for crash logs with "Pro Tools" in the name

**Debug considerations**:
- AAX plugins must be codesigned for release, but debug builds can be unsigned
- Pro Tools has a development mode for testing unsigned AAX plugins
- Use PACE iLok for testing signed builds

## Studio One

**Supported formats**: VST3, AU

**Plugin scanning**:
- Studio One → Options → Locations → VST Plug-ins → Rescan
- Maintains a blocklist for crashed plugins

**Debug features**:
- Plugin Manager shows load status
- Log file: check Console.app for "Studio One" entries
- Studio One can run plugins in sandbox mode

**Plugin crash behavior**:
- Crashed plugins are blocklisted
- Reset blocklist: delete blocklist file in:
  ```
  ~/Library/Application Support/PreSonus/Studio One <version>/
  ```

## General Tips

**Binary architecture check**:
```bash
file /path/to/plugin.vst3/Contents/MacOS/PluginName
# Should show: Mach-O 64-bit bundle arm64 (on Apple Silicon)
```

**Check loaded libraries**:
```bash
otool -L /path/to/plugin.vst3/Contents/MacOS/PluginName
```

**Check exported symbols**:
```bash
nm -gU /path/to/plugin.vst3/Contents/MacOS/PluginName | head -20
```

**Verify Info.plist**:
```bash
plutil -p /path/to/plugin.vst3/Contents/Info.plist
```

**Console.app filtering**:
Open Console.app and filter by the DAW process name or "AudioComponent" to see plugin-related system messages.
