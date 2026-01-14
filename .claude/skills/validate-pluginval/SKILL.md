---
name: validate-pluginval
description: Use this skill to validate VST3 and AudioUnit plugins with pluginval, if installed.
---

# pluginval Skill

Use this skill to validate audio plugins using Tracktion's pluginval tool. pluginval is a cross-platform validator that tests VST3 and AudioUnit plugins (does NOT support CLAP).

## Installation

pluginval must be downloaded and installed manually:

1. Download from [GitHub Releases](https://github.com/Tracktion/pluginval/releases)
2. Download the macOS version (typically `pluginval_macOS.zip`)
3. Extract and move `pluginval.app` to `/Applications/`

**Verify installation:**
```bash
/Applications/pluginval.app/Contents/MacOS/pluginval --help
```

## Basic Usage

```bash
# Validate a plugin with default strictness (level 5)
/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 5 /path/to/plugin

# Short form
/Applications/pluginval.app/Contents/MacOS/pluginval -s 5 /path/to/plugin
```

## Examples

```bash
# Validate VST3
/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 5 MPLUG_ROOT/build/debug/out/MPlugGain.vst3

# Validate AudioUnit
/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 5 ~/Library/Audio/Plug-Ins/Components/MPlugGain.component

# Validate FaustEffect
/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 5 MPLUG_ROOT/build/debug/out/FaustEffect.vst3
```

## Strictness Levels

| Level | Description |
|-------|-------------|
| 1-4 | Basic tests |
| 5 | **Recommended minimum** for host compatibility |
| 6-9 | Increasingly thorough tests |
| 10 | Most comprehensive (may take a long time) |

At levels 5 and above, pluginval automatically runs:
- `auval` for AudioUnits (macOS)
- VST3 `validator` for VST3 plugins

## Command Line Options

```bash
# Set strictness level (1-10)
--strictness-level 5
-s 5

# Skip GUI tests (useful for headless CI)
--skip-gui-tests

# Set timeout in milliseconds
--timeout-ms 30000

# Output logs to directory
--output-dir /path/to/logs

# Repeat tests multiple times
--repeat 3

# Randomize test order
--randomise

# Use specific random seed (for reproducibility)
--seed 0x374115a

# Verbose output
--verbose

# Show help
--help
-h
```

## Environment Variables

Command line options can be set as environment variables:
```bash
export STRICTNESS_LEVEL=5
export SKIP_GUI_TESTS=1
export TIMEOUT_MS=30000
```

## Exit Codes

| Code | Meaning |
|------|---------|
| 0 | All tests passed |
| 1 | One or more tests failed |

## Reproducing Failures

pluginval uses randomness for some tests. To reproduce a specific failure:

1. Note the random seed from the log output (e.g., `Random seed: 0x374115a`)
2. Re-run with that seed:
```bash
/Applications/pluginval.app/Contents/MacOS/pluginval --seed 0x374115a --strictness-level 5 /path/to/plugin
```

## CI Integration

pluginval is ideal for CI pipelines:

```bash
# Exit with error if validation fails
/Applications/pluginval.app/Contents/MacOS/pluginval \
  --strictness-level 5 \
  --skip-gui-tests \
  --timeout-ms 60000 \
  /path/to/plugin.vst3

# Check exit code
if [ $? -ne 0 ]; then
  echo "Plugin validation failed!"
  exit 1
fi
```

## What pluginval Tests

- Plugin loading and instantiation
- Parameter automation and recall
- State save/restore (presets)
- Audio processing at various sample rates and buffer sizes
- Bus configurations
- GUI creation/destruction
- Memory allocations on audio thread (macOS AU only)
- Edge cases and stress conditions

## Common Issues

### Timeout Errors
Increase timeout: `--timeout-ms 60000`

### GUI Test Failures in CI
Skip GUI tests: `--skip-gui-tests`

### Intermittent Failures
Use `--repeat 3` to catch race conditions, or `--seed` to reproduce specific failures.

### Plugin Not Found
- Use absolute paths
- Ensure the plugin is properly signed (macOS)
- Check the plugin format is supported

## Known Limitations

### No CLAP Support
pluginval does not support CLAP format. Use `clap-validator` for CLAP plugins.

### Multi-Bus VST3 Plugins May Crash
Plugins with multiple audio buses (e.g., multi-output instruments, sidechain effects) may cause pluginval to crash during VST3 validation. This is a known pluginval limitation.

**Workaround:** If pluginval crashes on your VST3:
1. Use the official Steinberg VST3 validator instead
2. Test the AU version with pluginval (usually works)
3. Verify with `auval` for AU format

**Affected mPlug examples:**
- MPlugDrumMachine (5 output buses) - crashes pluginval VST3
- MPlugSidechainCompressor (2 input buses) - crashes pluginval VST3

Both pass Steinberg's validator and auval, indicating this is a pluginval issue.

## Comparison with Other Validators

| Tool | Formats | Platform | Focus |
|------|---------|----------|-------|
| pluginval | VST3, AU | Cross-platform | Comprehensive, CI-friendly |
| auval | AU only | macOS | Apple's official AU validator |
| VST3 validator | VST3 only | Cross-platform | Steinberg's official validator |
| clap-validator | CLAP only | Cross-platform | CLAP consortium's validator |

## Related

- AudioUnit validation: See `auval.md` skill
- VST3 validation: See `vst3-validator.md` skill
- VST3 UI testing: See `vst3-editorhost.md` skill

## Resources

- [GitHub Repository](https://github.com/Tracktion/pluginval)
- [Releases](https://github.com/Tracktion/pluginval/releases)
- [Melatonin Blog: pluginval Best Practices](https://melatonin.dev/blog/pluginval-is-a-plugin-devs-best-friend/)
