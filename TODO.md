# MPLUG TODO

Gaps in the plugin abstraction, prioritized by impact.

## Implemented

- Plugin concept with `prepare()`/`reset()`/`process()` lifecycle
- Multi-bus audio I/O with BusInfo (Main, Aux, SideChain), flexible channels, surround up to 7.1
- Parameters with name, range, flags (Automatable, Stepped, Hidden, Bypass, ReadOnly), units, value strings
- Parameter formatting utilities (`formatParameterValue` / `parseParameterValue`)
- State persistence with versioned binary format (magic + version + param values)
- Optional MIDI via `processesMidi()`/`generatesMidi()` compile-time detection
- Sample-accurate MIDI events across all formats
- MIDI output via `generatesMidi()` + `midiOutput()` (CLAP, VST3, VST2, AUv2, AUv3, WCLAP, standalone app)
- MPE support in SynthEngine/VoiceAllocator (per-channel pitch bend, pressure, timbre)
- Optional editor with embed, resize, DPI scaling, constrain
- Tail length via optional `tailSeconds()`, fixed or state-dependent (CLAP, VST3, VST2, AUv2, AUv3, WCLAP)
- Adapters: CLAP, VST3, AUv2, AUv3, AAX, Standalone App, CLI, WCLAP, MCP App, Python, Faust
- RTSan integration for real-time safety testing
- Host transport via optional `setTransport(const TransportInfo&)`: tempo, time signature, play/record/loop state, song position (CLAP, VST3, VST2, AUv2, AUv3, AAX, WCLAP)

---

## High Priority

Expected by most hosts and plugin developers.

### Latency Reporting
Hardcoded to 0 in all adapters. No `T::latency()` in the Plugin concept. Plugins like lookahead limiters can't declare latency to the host.

### Parameter Change Notifications (Plugin → Host)
No `beginEdit()`/`endEdit()` gesture tracking. No way for a plugin to tell the host a parameter changed from the GUI. CLAP never writes to `out_events` in `paramsFlush()`, VST3 never calls `performEdit()`. DAW automation recording from the GUI won't work correctly without this.

### Sample-Accurate Parameter Automation
VST3 reads only the last point in each parameter queue. CLAP applies parameter values instantly. No per-sample automation ramps available to plugins.

### MIDI Input in AudioUnit Adapters
The AUv2 adapter accepts host MIDI but discards it, and the AUv3 adapter only calls duck-typed `noteOn()`/`noteOff()` methods. Neither passes `MidiEvent`s to `process()`, so MIDI-driven plugins (including the arpeggiator) receive no input as AudioUnits.

### MIDI Output in AAX and Max
AAX needs an output MIDI node declared in the effect description; Max has no MIDI outlet. Neither sends `midiOutput()` events.

---

## Medium Priority

Needed for more advanced plugins.

### Parameter Groups / Hierarchy
Flat parameter lists only. No `group` or `module` field in `ParameterInfo`. CLAP module path is empty, VST3 has no `IUnitInfo`. Large plugins become hard to navigate in host UIs.

### Custom State Data
Only parameter values are serialized. No hook for saving wavetables, sample paths, IR references, or other custom binary data alongside parameters.

### Note Expressions
CLAP `CLAP_EVENT_NOTE_EXPRESSION` and VST3 note expression events are not bridged to the plugin. Per-note volume, pan, tuning, vibrato, and brightness are unavailable.

### Value Strings in CLAP / VST3
`ParameterInfo::valueStrings` exists and works in the app/CLI UI, but CLAP `paramsValueToText` and VST3 `toString` don't use it — they fall through to numeric formatting for enum/stepped parameters.

### State Versioning / Migration
Version field is hardcoded to 1. No mechanism for plugins to handle state upgrades when parameters are added, removed, or reordered between versions.

### Bus Activation Callbacks
Plugins can declare optional buses but can't react when the host activates or deactivates them. Adapters track active channel counts internally but don't inform the plugin.

### Preset Management
No user preset API, no CLAP `preset-load` extension, no VST3 program lists. Plugins can't expose factory presets to the host.

---

## Lower Priority

Nice to have for niche or advanced use cases.

- **Non-linear parameter scaling** — No log/exp curves in the parameter system. Values are always linear min–max.
- **Parameter modulation** — No CLAP `CLAP_EVENT_PARAM_MOD` support. Host can't modulate parameters separately from automation.
- **Floating editor windows** — Only embedded editors. `guiSetTransient()` returns false.
- **Double (64-bit) processing** — VST3 only handles `kSample32`.
- **MIDI 2.0 / SysEx / Program Change** — Not in `MidiEvent` types.
- **MPE host negotiation** — `AllocatorConfig` has MPE settings but they aren't communicated to the host via CLAP/VST3 extensions.
- **Timer / idle callback** — No periodic callback for UI updates (meter animation, etc.). Plugins must roll their own.
- **Dynamic bus configuration** — Bus topology is fixed at compile time. Can't add/remove buses at runtime.
- **Channel layout semantics** — Buses declare a raw channel count, not a named layout (e.g., "5.1" vs "5.1 cinema").
- **Tail change notifications** — Hosts are not told when `tailSeconds()` changes (CLAP `host_tail->changed`, AU property listeners); they see the new value the next time they query.
- **Dirty state tracking** — No mechanism to tell the host the plugin state has changed (for save prompts).
- **Offline / render mode** — No quality vs realtime flag in process context.
- **Transport in hostless wrappers** — The standalone app, CLI, Python, Max and MCP App host never call `setTransport()`; there is no internal tempo/play clock for tempo-synced plugins outside a DAW.
- **Mid-block transport changes** — `TransportInfo` describes the first sample of the block only; tempo ramps and CLAP mid-block transport events are not split out.
- **Voice info** — No way for instruments to report active voice count.
- **Track / context info** — No track name, color from host.
- **Undo integration** — No host undo/redo hooks.
- **MIDI CC to parameter mapping** — No declarative CC-to-parameter binding.

---

## Reference: Key Format Capabilities Not Yet Bridged

### VST3
- `IParamValueQueue` — sample-accurate automation (currently only last point read)
- `INoteExpressionController` — note expressions
- `IUnitInfo` — parameter groups and program lists
- `IMidiMapping` — CC-to-parameter
- `kSample64` — double processing

### CLAP
- `CLAP_EXT_LATENCY` / `CLAP_EXT_TAIL`
- `CLAP_EVENT_PARAM_MOD` — parameter modulation
- `CLAP_EVENT_NOTE_EXPRESSION` — note expressions
- `CLAP_EXT_VOICE_INFO` — polyphony reporting
- `CLAP_EXT_PRESET_LOAD` — preset browsing
- `CLAP_EXT_TRACK_INFO` — track metadata

### AudioUnit
- `kAudioUnitProperty_Latency` / `kAudioUnitProperty_TailTime`
- `kAudioUnitProperty_ParameterClumpName` — parameter groups
- `kAudioUnitProperty_MIDIOutputCallbackInfo` — MIDI output
