---
name: validate-clap
description: Use this skill to validate CLAP plugins using clap-validator, if installed.
---

# CLAP Validator Skill

Use this skill to validate CLAP plugins using the clap-validator tool.

## Installation

### Option 1: Download Pre-built Binary

1. Download from [GitHub Releases](https://github.com/free-audio/clap-validator/releases)
2. Extract and place in your PATH or `/usr/local/bin/`

**Note:** macOS builds are unsigned. You may need to remove the quarantine attribute:
```bash
xattr -dr com.apple.quarantine /path/to/clap-validator
```

### Option 2: Build from Source

The clap-validator is included as a submodule:

```bash
cd /Users/oli/Dev/mplug/modules/clap-validator

# Build with Cargo (requires Rust)
cargo build --release

# Binary will be at target/release/clap-validator
```

To install Rust if needed:
```bash
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh
```

## Basic Usage

```bash
# Validate a CLAP plugin
clap-validator validate /path/to/plugin.clap

# Show only failed tests
clap-validator validate --only-failed /path/to/plugin.clap

# Show help
clap-validator validate --help
```

## Examples

```bash
# Validate MPlugGain
clap-validator validate /Users/oli/Dev/mplug/build/debug/out/MPlugGain.clap

# Validate FaustEffect
clap-validator validate /Users/oli/Dev/mplug/build/debug/out/FaustEffect.clap

# Validate installed plugin
clap-validator validate ~/Library/Audio/Plug-Ins/CLAP/MPlugGain.clap

# Validate multiple plugins
clap-validator validate /path/to/plugin1.clap /path/to/plugin2.clap
```

## Commands

```bash
# Validate plugins
clap-validator validate [OPTIONS] <PLUGIN_PATHS>...

# List available tests
clap-validator list tests

# List tests with descriptions (JSON format)
clap-validator list tests --json

# List presets for plugins
clap-validator list presets /path/to/plugin.clap
```

## Validation Options

```bash
# Show only failed and warning tests
--only-failed

# Run tests in current process (for debugging)
--in-process

# Filter to specific test
--test-filter <TEST_NAME>

# Disable parallel test execution
--no-parallel

# Set verbosity level
--verbosity <LEVEL>    # debug, info, warn, error
```

## Debugging Failed Tests

1. List available tests:
```bash
clap-validator list tests
```

2. Run specific test in-process (allows debugger attachment):
```bash
clap-validator validate --in-process --test-filter <test-name> /path/to/plugin.clap
```

## Test Categories

clap-validator runs tests including:

| Category | Description |
|----------|-------------|
| Plugin loading | Library symbols, entry point, factory |
| Descriptors | Plugin ID, name, features, categories |
| Parameters | Info, ranges, text conversion, automation flags |
| State | Save/load, empty state handling |
| Audio processing | Activation, processing, thread safety |
| Fuzzing | Random parameter values, random audio/MIDI |
| Presets | Discovery, loading (if supported) |

## Exit Codes

| Code | Meaning |
|------|---------|
| 0 | All tests passed |
| Non-zero | One or more tests failed |

## CI Integration

```bash
# Basic CI validation
clap-validator validate --only-failed /path/to/plugin.clap
if [ $? -ne 0 ]; then
  echo "CLAP validation failed!"
  exit 1
fi
```

## Common Issues

### Unsigned Binary on macOS
```bash
xattr -dr com.apple.quarantine /path/to/clap-validator
```

### Plugin Crashes
Tests run in separate processes by default. Use `--in-process` with a debugger to investigate:
```bash
lldb -- clap-validator validate --in-process --test-filter <test> /path/to/plugin.clap
```

### Parameter Test Failures
- Ensure `CLAP_PARAM_IS_READONLY` is not combined with `CLAP_PARAM_IS_AUTOMATABLE`
- Check parameter ranges and default values are valid
- Verify text-to-value and value-to-text conversions

### State Test Failures
- Ensure `clap_plugin_state::load()` returns `false` for empty/invalid state
- Check thread safety in state save/load

## Related

- CLAP SDK: `/Users/oli/Dev/mplug/modules/clap/`
- pluginval: Does NOT support CLAP - see `pluginval.md` skill for VST3/AU validation
- VST3 validation: See `vst3-validator.md` skill
- AudioUnit validation: See `auval.md` skill

## Resources

- [clap-validator GitHub](https://github.com/free-audio/clap-validator)
- [CLAP Specification](https://github.com/free-audio/clap)
- [Releases](https://github.com/free-audio/clap-validator/releases)
