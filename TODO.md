# MPLUG TODO

Gaps in the plugin abstraction, prioritized by impact.

## Implemented

- Plugin concept with `prepare()`/`reset()`/`process()` lifecycle
- Multi-bus audio I/O with BusInfo (Main, Aux, SideChain), flexible channels, surround up to 7.1
- Parameters with name, range, flags (Automatable, Stepped, Hidden, Bypass, ReadOnly), units, value strings
- Parameter formatting utilities (`formatParameterValue` / `parseParameterValue`)
- State persistence: auto-serialized parameters, optional `saveCustomState()`/`loadCustomState()`, or raw `saveState()`/`loadState()`
- Static latency reporting via `T::latency()` (CLAP, VST3, AUv2, AUv3, AAX, VST2, WCLAP)
- Optional MIDI via `processesMidi()`/`generatesMidi()` compile-time detection
- Sample-accurate MIDI input in CLAP, VST3, AAX, VST2, AUv2, AUv3
- MIDI output via `generatesMidi()` + `midiOutput()` (CLAP, VST3, VST2, AUv2, AUv3, WCLAP, standalone app)
- Tail length via optional `tailSeconds()`, fixed or state-dependent (CLAP, VST3, VST2, AUv2, AUv3, WCLAP)
- Host transport via optional `setTransport(const TransportInfo&)`: tempo, time signature, play/record/loop state, song position (CLAP, VST3, VST2, AUv2, AUv3, AAX, WCLAP)
- MPE support in SynthEngine/VoiceAllocator (per-channel pitch bend, pressure, timbre)
- Optional editor with embed, resize, DPI scaling, min/max/aspect-ratio constraints
- `EditorHost`: parameter gestures (UI → host) and host → UI parameter sync (CLAP, VST3, AUv2, VST2)
- Float or double processing via `SampleType`
- Adapters: CLAP, VST3, VST2, AUv2, AUv3, AAX, Standalone App, CLI, WCLAP, MCP App, Max/MSP, Python, Faust
- RTSan integration for real-time safety testing

---

## High Priority

Expected by most hosts and plugin developers.

### MIDI Output in AAX and Max
AAX needs an output MIDI node declared in the effect description; Max has no MIDI outlet. Neither sends `midiOutput()` events.

### Sample-Accurate Parameter Automation
VST3 reads only the last point in each parameter queue. AUv2 ramped events jump straight to the end value. CLAP applies parameter values without splitting the block. No per-sample automation ramps are available to plugins.

### Value Text in Format Adapters
`mplug_parameter_format.h` is only used by the app and Max adapters. CLAP and AUv2 hand-roll their own formatting, VST3 has no `getParamStringByValue`/`getParamValueByString` override, and AUv3 passes `valueStrings:nil`. Only VST2 uses `ParameterInfo::valueStrings`. Route every adapter through `formatParameterValue`/`parseParameterValue` so enum parameters show their labels in every host.

### Stable Parameter IDs
A parameter's index is its host-facing ID in every format, and state is stored as an index-ordered vector. Reordering, inserting or removing a parameter breaks saved automation and sessions. Add an explicit stable ID to `ParameterInfo` before more plugins are written against the current API.

### EditorHost in AUv3 and AAX
Neither adapter hands an `EditorHost` to the plugin, so GUI edits are not reported to the host (no automation recording) and host-originated changes don't reach the editor.

---

## Medium Priority

Needed for more advanced plugins.

### State Versioning / Migration
No version field or hook for plugins to handle state upgrades when parameters are added, removed, or reordered between versions. Closely tied to stable parameter IDs.

### Dynamic Latency
`T::latency()` is static and evaluated at compile time. Plugins whose latency depends on a parameter (lookahead time, oversampling quality) can't change it or notify the host.

### Parameter Groups / Hierarchy
Flat parameter lists only. No `group` or `module` field in `ParameterInfo`. CLAP module path is empty, VST3 has no `IUnitInfo`, AU has no clumps. Large plugins become hard to navigate in host UIs.

### Non-Linear Parameter Scaling
No log/exp curves in the parameter system. Normalization is always linear min–max, which makes frequency and time parameters awkward on host generic UIs and automation lanes.

### Note Expressions
CLAP `CLAP_EVENT_NOTE_EXPRESSION` and VST3 note expression events are not bridged to the plugin. Per-note volume, pan, tuning, vibrato, and brightness are unavailable.

### Bus Activation Callbacks
Plugins can declare optional buses but can't react when the host activates or deactivates them. Adapters track active channel counts internally but don't inform the plugin.

### Preset Management
No factory or user preset API, no CLAP `preset-load` extension, no VST3 program lists.

### Linux Editors
CLAP, VST3 and VST2 accept X11 parent windows, but no example ships a Linux editor (gain and the WCLAP host have macOS and Windows only) and the Faust editor is macOS and Windows only. There is no shared embedding helper for X11.

---

## Lower Priority

Nice to have for niche or advanced use cases.

- **Parameter modulation** — No CLAP `CLAP_EVENT_PARAM_MOD` support. Host can't modulate parameters separately from automation.
- **Floating editor windows** — Only embedded editors.
- **AAX editor resizing** — `GetViewSize` reports the default size only.
- **MIDI 2.0 / SysEx / Program Change** — Not in `MidiEvent` types.
- **MPE host negotiation** — `AllocatorConfig` has MPE settings but they aren't communicated to the host via CLAP/VST3 extensions.
- **Timer / idle callback** — No framework-provided periodic UI callback. Editors run their own timer to drain `EditorHost::popParameterChange()`.
- **Dynamic bus configuration** — Bus topology is fixed at compile time. Can't add/remove buses at runtime.
- **Channel layout semantics** — Buses declare a raw channel count, not a named layout (e.g., "5.1" vs "5.1 cinema").
- **WCLAP MIDI input** — Only note on/off events are handled; raw MIDI (CC, pitch bend, pressure) is ignored.
- **Tail length in AAX** — `tailSeconds()` is not reported to Pro Tools.
- **Tail change notifications** — Hosts are not told when `tailSeconds()` changes (CLAP `host_tail->changed`, AU property listeners); they see the new value the next time they query.
- **Dirty state tracking** — No mechanism to tell the host the plugin state has changed (for save prompts).
- **Offline / render mode** — No quality vs realtime flag in process context.
- **Transport in hostless wrappers** — The standalone app, CLI, Python, Max and MCP App host never call `setTransport()`; there is no internal tempo/play clock for tempo-synced plugins outside a DAW.
- **Mid-block transport changes** — `TransportInfo` describes the first sample of the block only; tempo ramps and CLAP mid-block transport events are not split out.
- **Voice info** — No way for instruments to report active voice count.
- **Track / context info** — No track name, color from host.
- **Undo integration** — No host undo/redo hooks.
- **MIDI CC to parameter mapping** — No declarative CC-to-parameter binding.
- **Screenshot capture on Linux** — `captureWindow()` in `mplug_app_capture_generic.cpp` is a stub; macOS and Windows capture.
- **Prebuilt libfaust on Windows** — The automatic download is Apple only. Windows needs a Faust install with the interpreter backend (found under `%ProgramFiles%/Faust`, or set `FAUST_LIBRARY` and `FAUST_INCLUDE_DIR`). Building Faust's `staticlib` target from source with MSVC and `backends/interp.cmake` works; its build does not support Clang on Windows.
- **WCLAP host editor on Linux** — macOS and Windows have editors; the Linux build has no `createEditor()` at all.
- **Thread and real-time sanitizers on Windows** — Neither TSan nor RTSan (compiler or standalone library) supports Windows, so only the `asan` preset works there (with Clang).

---

## Reference: Key Format Capabilities Not Yet Bridged

### VST3
- `IParamValueQueue` — sample-accurate automation (currently only last point read)
- `getParamStringByValue` / `getParamValueByString` — value text
- `INoteExpressionController` — note expressions
- `IUnitInfo` — parameter groups and program lists
- `IMidiMapping` — CC-to-parameter

### CLAP
- `CLAP_EVENT_PARAM_MOD` — parameter modulation
- `CLAP_EVENT_NOTE_EXPRESSION` — note expressions
- `CLAP_EXT_VOICE_INFO` — polyphony reporting
- `CLAP_EXT_PRESET_LOAD` — preset browsing
- `CLAP_EXT_TRACK_INFO` — track metadata

### AudioUnit
- `kAudioUnitProperty_ParameterClumpName` — parameter groups
- `EditorHost` for AUv3 view controllers

### AAX
- `EditorHost` — parameter gestures from the GUI
- MIDI output node
- Tail length
- Resizable editor
