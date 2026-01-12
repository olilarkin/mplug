---
name: validate-pluginval
description: Use this skill to validate VST3 plugins using Steinberg's validator tool, which must be built
---

# VST3 Validator Skill

Use this skill to validate VST3 plugins using Steinberg's validator tool

## Basic Usage

```bash
# Validate a VST3 plugin
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/validator /path/to/plugin.vst3
```

## Examples

```bash
# Validate MPlugGain
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/validator MPLUG_ROOT/build/debug/out/MPlugGain.vst3

# Validate FaustEffect
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/validator MPLUG_ROOT/build/debug/out/FaustEffect.vst3

# Validate installed plugin
MPLUG_ROOT/modules/vst3sdk/build/bin/Release/validator ~/Library/Audio/Plug-Ins/VST3/MPlugGain.vst3
```

## Options

```bash
# Run extensive tests (takes longer but more thorough)
validator -e /path/to/plugin.vst3

# Quiet mode - only print errors
validator -q /path/to/plugin.vst3

# Run only a specific test suite
validator -suite "General Tests" /path/to/plugin.vst3

# Test only a specific processor class ID
validator -cid "ABCD1234..." /path/to/plugin.vst3

# Use local instance per test (isolates tests)
validator -l /path/to/plugin.vst3
```

## Listing Plugins

```bash
# List all installed VST3 plugins
validator -list

# List snapshots from all installed plugins
validator -snapshots
```

## Test Suites

The validator runs multiple test suites:

| Suite | Description |
|-------|-------------|
| General Tests | Basic plugin loading and info |
| Single Precision | 32-bit audio processing |
| Double Precision | 64-bit audio processing |
| Bus Activation | Bus enable/disable handling |
| Bus Arrangement | Channel configuration |
| Parameters | Parameter handling and automation |
| State | Preset save/restore |
| Editor | UI creation/destruction |
| Process Context | Transport and tempo handling |

## Building the Validator

If the validator isn't built:

```bash
cd MPLUG_ROOT/modules/vst3sdk
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target validator
```

## Common Issues

### Plugin Not Loading
- Check the binary architecture matches (arm64 vs x86_64)
- Verify all dependencies are bundled or available
- Check Console.app for crash logs

### Test Failures
- **State tests**: Ensure `getState`/`setState` are implemented correctly
- **Parameter tests**: Check parameter IDs are stable and unique
- **Bus tests**: Verify channel configurations are valid

### Extensive Test Failures
The `-e` flag runs stress tests that may reveal:
- Memory leaks
- Thread safety issues
- Edge cases in parameter handling

## Comparing with auval

| Feature | VST3 validator | auval |
|---------|---------------|-------|
| Format | VST3 | AudioUnit |
| Test depth | Comprehensive | Comprehensive |
| Real-time safety | Basic | `-real-time-safety` option |
| Memory testing | Via `-e` | Via `-w` + leaks |
| Stress testing | Via `-e` | Via `-stress` |

## Related

- EditorHost for UI testing: See `vst3-editorhost.md` skill
- AudioUnit validation: See `auval.md` skill
