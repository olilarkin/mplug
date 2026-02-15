# Debug DAW

Debug MPLUG plugin builds running inside DAWs using lldb and DAW-specific diagnostics.

## When to Use

When the user reports a plugin crash, load failure, or unexpected behavior inside a DAW and needs to attach a debugger or investigate the issue.

## Attaching lldb to a DAW

### Prerequisites

Debug builds (`cmake --preset debug`) include symbols (`-g`) and no optimization (`-O0`), which is required for useful debugging. Ensure the plugin is built with the debug preset and deployed before attaching.

### macOS SIP Restrictions

System Integrity Protection blocks debugger attachment to codesigned applications. Workarounds:

1. **Reaper**: Download the unsigned/development build from https://www.reaper.fm/download.php (scroll to "Older builds / Other packages" section for unsigned)
2. **Other DAWs**: Re-sign with debug entitlement:
   ```bash
   codesign --force --sign - --entitlements /dev/stdin /path/to/DAW.app <<EOF
   <?xml version="1.0" encoding="UTF-8"?>
   <!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
   <plist version="1.0">
   <dict>
     <key>com.apple.security.get-task-allow</key>
     <true/>
   </dict>
   </plist>
   EOF
   ```
3. **Last resort**: Disable SIP (requires reboot into Recovery Mode — not recommended)

### Attach Workflow

1. Launch the DAW normally
2. Load the plugin in the DAW (add to a track)
3. Find the DAW process:
   ```bash
   pgrep -l -i reaper    # or logic, ableton, bitwig, etc.
   ```
4. Attach lldb:
   ```bash
   lldb -n REAPER        # attach by process name
   lldb -p <PID>         # attach by PID
   ```
5. Set breakpoints on plugin code:
   ```
   b MPlugGain::process
   b MPlugGain::setParameterValue
   b MPlugGain::prepare
   ```
6. Continue execution:
   ```
   c
   ```
7. When a breakpoint hits, inspect state with `bt`, `frame variable`, `p <expr>`

### Common Breakpoints

| Scenario | Breakpoint |
|----------|-----------|
| Crash on load | `b <PluginClass>::prepare` |
| Parameter issue | `b <PluginClass>::setParameterValue` |
| Audio glitch | `b <PluginClass>::process` |
| State save/load | `b <PluginClass>::getParameterValue` |
| VST3 entry | `b GetPluginFactory` |
| AU entry | `b <PluginClass>AUv2Factory` |
| CLAP entry | `b clap_entry` |

### Crash Investigation

If the plugin has already crashed, check for crash reports:

```bash
# Recent crash logs (macOS)
ls -lt ~/Library/Logs/DiagnosticReports/ | head -20

# Read the most recent DAW crash
cat "$(ls -t ~/Library/Logs/DiagnosticReports/REAPER*.ips 2>/dev/null | head -1)"

# System log for plugin load failures
log show --last 5m --predicate 'process == "AudioComponentRegistrar" OR process == "REAPER"' --style compact
```

### Useful lldb Commands

| Command | Purpose |
|---------|---------|
| `bt` | Full backtrace |
| `bt all` | Backtrace all threads |
| `frame variable` | Show local variables |
| `p expression` | Evaluate expression |
| `image lookup -n <symbol>` | Find symbol in loaded images |
| `image list -b` | List loaded dylibs/bundles |
| `thread list` | Show all threads |
| `watchpoint set variable <var>` | Break on variable change |

## DAW-Specific Reference

For per-DAW debug tips (Reaper, Logic, Ableton, Bitwig, Pro Tools, Studio One), consult `references/daw-specifics.md`.
