---
name: validate-audiounit
description: Use this skill to validate AudioUnit v2 and v3 plugins using Apple's `auval` tool.
---
# AudioUnit Validation (auval) Skill

## Basic Usage

```bash
# Validate an effect (aufx)
auval -v aufx <subtype> <manufacturer>

# Validate an instrument (aumu)
auval -v aumu <subtype> <manufacturer>

# Validate a MIDI-controlled effect (aumf)
auval -v aumf <subtype> <manufacturer>

# Validate a MIDI processor (aumi)
auval -v aumi <subtype> <manufacturer>
```

## Examples

```bash
# Validate MPlugGain (effect)
auval -v aufx gain MPlg

# Validate FaustEffect
auval -v aufx fxEf MPlg
```

## Listing AudioUnits

```bash
# List all registered AudioUnits
auval -a

# List all AUs with their file locations
auval -al

# List AUs without instantiating them (faster)
auval -l

# List all effects
auval -s aufx

# List all instruments
auval -s aumu
```

## AudioUnit Types

| Type | Description | Example |
|------|-------------|---------|
| `aufx` | Effect | Gain, EQ, Reverb |
| `aumu` | Music Device (Instrument) | Synth, Sampler |
| `aumf` | Music Effect (MIDI-controlled) | Arpeggiator with audio |
| `aumi` | MIDI Processor | MIDI filter, transposer |
| `aufc` | Format Converter | Sample rate converter |
| `auou` | Output | Audio output |
| `aupn` | Panner | Surround panner |
| `augn` | Generator | Noise generator |

## Validation Options

```bash
# Basic open/initialize test only (fast, good for debugging)
auval -o -v aufx gain MPlg

# Run with stress test (multi-thread test for race conditions)
auval -stress -v aufx gain MPlg

# Run with real-time safety test (requires sudo, uses dtrace)
sudo auval -real-time-safety -v aufx gain MPlg

# Repeat validation N times (catches open/init bugs)
auval -r 5 -v aufx gain MPlg

# Stop on first error (useful for debugging)
auval -de -v aufx gain MPlg

# Quiet mode (errors/warnings only)
auval -q -v aufx gain MPlg

# Wait after finish (for memory profiling with 'leaks' tool)
auval -w -v aufx gain MPlg

# Load AudioUnit out-of-process
auval -oop -v aufx gain MPlg
```

## Memory Leak Testing

```bash
# Start auval with leak detection
export MallocStackLogging=1
auval -v aufx gain MPlg -w -q

# In another terminal, find the PID and check for leaks
ps axc | awk '{if ($5=="auvaltool") print $1}'
leaks <PID>
```

## AUv2 vs AUv3 Conflicts

AudioUnit v2 and v3 plugins are identified by their type+subtype+manufacturer code. If both formats use the same codes, they will conflict in the system.

**Best Practice:** Use different subtypes for AUv2 and AUv3 during development:

```cmake
mplug_add_plugin(MyPlugin
  AU_SUBTYPE "myPl"      # For AUv2
  AUV3_SUBTYPE "myP3"    # For AUv3 (different!)
)
```

This allows both formats to be registered and tested independently. For production, you may use the same subtype if you only ship one format.

**Checking for conflicts:**
```bash
# List all AUs and look for duplicates
auval -a | grep -i "mypl"
```

## Common Issues

### AU Not Found
```
FATAL ERROR: didn't find the component
```
- Rescan: `killall -9 AudioComponentRegistrar`
- Check Info.plist for correct type/subtype/manufacturer
- Verify plugin is in `~/Library/Audio/Plug-Ins/Components/`

### Class Collision Warning
```
objc: Class XYZ is implemented in both...
```
- Each plugin must have unique Objective-C class names
- mPlug generates unique view factory names automatically

### Cocoa UI Not Found
- Check bundle ID matches Info.plist
- Verify `kAudioUnitProperty_CocoaUI` returns correct bundle URL
- Ensure view factory class is exported in binary

## Force AU Rescan

```bash
# Kill the registration daemon to force rescan
killall -9 AudioComponentRegistrar

# Wait a moment, then list AUs
sleep 2
auval -a
```

## Integration with DAWs

After validation passes, test in actual DAWs:
- **Logic Pro**: Most thorough AU host
- **GarageBand**: Good for basic testing
- **Ableton Live**: Tests AU alongside VST3
- **REAPER**: Flexible, good error reporting

## Related

- VST3 validation: `/Users/oli/Dev/mplug/modules/vst3sdk/build/bin/Release/validator`
- EditorHost for UI testing: See `vst3-editorhost.md` skill
