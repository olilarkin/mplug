---
name: rtsan
description: Use this skill to test plugins for real-time safety violations (malloc, mutex, I/O on the audio thread) using RTSan.
---

# RTSan Skill

Test plugins for real-time safety violations. RTSan detects calls to malloc, free, mutex lock, file I/O, and other blocking operations that must never happen on the audio thread.

## Two Approaches

### Compiler RTSan (full instrumentation)

Requires Clang 18+ with `-fsanitize=realtime` support. Instruments every function call automatically -- nothing escapes detection.

```bash
cmake --preset rtsan && cmake --build --preset rtsan
```

### Standalone RTSan (works in DAWs)

Links pre-built RTSan binaries into plugin targets. Works with any compiler. The process callbacks in all format adapters are marked as real-time contexts. Use this to test plugins loaded inside DAW hosts.

```bash
cmake --preset rtsan-standalone && cmake --build --preset rtsan-standalone
```

## Testing

### Run unit tests with RTSan

```bash
# Compiler RTSan
ctest --preset rtsan

# Standalone RTSan
ctest --preset rtsan-standalone
```

### Run standalone app (catches violations during audio playback)

```bash
# Run headless (audio I/O active, no GUI)
"./build/rtsan-standalone/out/MPlug Gain.app/Contents/MacOS/MPlug Gain" --headless

# Run with GUI
open "./build/rtsan-standalone/out/MPlug Gain.app"
```

### Test in a DAW (standalone RTSan only)

1. Build with `rtsan-standalone` preset
2. Deploy the plugin using the `/deploy` skill (symlink to system plugin directories)
3. Load the plugin in a DAW
4. Play audio -- RTSan violations print to stderr / the system console (Console.app on macOS)

```bash
# Deploy rtsan-standalone build to DAW plugin directories
ln -sf "/Users/oli/Dev/MyPlug/build/rtsan-standalone/out/MPlugGain.vst3" ~/Library/Audio/Plug-Ins/VST3/
ln -sf "/Users/oli/Dev/MyPlug/build/rtsan-standalone/out/MPlugGain.component" ~/Library/Audio/Plug-Ins/Components/
ln -sf "/Users/oli/Dev/MyPlug/build/rtsan-standalone/out/MPlugGain.clap" ~/Library/Audio/Plug-Ins/CLAP/
```

## Reading RTSan Output

When a violation is detected, RTSan prints a stack trace showing:
- The blocking call (e.g., `malloc`, `pthread_mutex_lock`)
- The call stack leading to it
- The real-time context entry point (the process callback)

Example output:
```
==12345==ERROR: RealtimeSanitizer: unsafe-library-call
Call to blocking function malloc in real-time context!
    #0 ... in malloc
    #1 ... in std::vector<float>::resize(...)
    #2 ... in MyPlugin::process(...)
```

## Which Approach to Use

| Scenario | Recommended |
|----------|-------------|
| Quick check during development | Compiler RTSan (`rtsan`) |
| Testing inside a DAW | Standalone RTSan (`rtsan-standalone`) |
| CI pipeline (if Clang 18+ available) | Compiler RTSan (`rtsan`) |
| CI pipeline (any compiler) | Standalone RTSan (`rtsan-standalone`) |
| Finding violations in host code | Compiler RTSan (`rtsan`) |
| Finding violations in plugin code only | Either works |

## How It Works

The standalone RTSan integration uses two macros from `include/mplug/mplug_rtsan.h`:

- **`MPLUG_RTSAN_INIT()`** -- called in each format adapter constructor. Initializes the RTSan runtime.
- **`MPLUG_RTSAN_SCOPED_REALTIME()`** -- placed at the top of each process callback. Tells RTSan that the current scope is a real-time context where blocking calls are forbidden.

When `MPLUG_ENABLE_RTSAN_STANDALONE` is OFF (the default), both macros expand to no-ops.

## Instrumented Callbacks

| Format | Adapter | Process Callback |
|--------|---------|-----------------|
| CLAP | `ClapAdapter` | `process()` |
| VST3 | `Vst3Adapter` | `process()` |
| AudioUnit v2 | `AudioUnitAdapter` | `render()` |
| AudioUnit v3 | `AUv3Adapter` | `processWithEvents()` |
| Standalone App | `AppAdapter` | `processSubBlock()` |
| CLI (realtime) | `CliAdapter` | `processSubBlock()` |

Note: The CLI offline `--process` command is intentionally not instrumented -- offline file processing does file I/O and allocations by design.
