# MPLUG TODO - Missing Plugin Abstraction Features

## Currently Implemented

- Plugin concept with `prepare()`/`reset()`/`process()` lifecycle
- Multi-bus audio I/O with BusInfo (Main, Aux, SideChain)
- Parameters with name, range, flags (Automatable, Stepped, Hidden, Bypass, ReadOnly)
- Parameter units (dB, Hz, ms, etc.) and formatting utilities
- Optional MIDI via `processesMidi()`/`generatesMidi()` detection
- Optional editor support

---

## Critical - Core Plugin Functionality

- [ ] **State Persistence** - `saveState(stream)`/`loadState(stream)` methods
- [ ] **Latency Reporting** - `getLatency()` returning samples of delay
- [ ] **Tail Time** - `getTailSamples()` for reverb/delay tails
- [ ] **Activate/Deactivate** - Lifecycle hooks for resource allocation
- [ ] **Parameter Gestures** - `beginEdit()`/`endEdit()` for undo grouping and touch automation

## High Priority - Automation & Host Integration

- [ ] **Host Callback Interface** - Abstract interface for bidirectional host communication
- [ ] **Transport/Musical Context** - Tempo, time signature, bar position, playing state, cycle
- [ ] **Sample-Accurate Parameter Automation** - Parameter changes with sample offsets in process block
- [ ] **Dynamic Latency/Tail Notifications** - Notify host when latency or tail changes

## Medium Priority - Advanced Parameters

- [ ] **Parameter Value Display** - Per-parameter `valueToString()`/`stringToValue()` overrides
- [ ] **Parameter Groups/Hierarchy** - Grouping for UI organization (e.g., "Filter/Cutoff")
- [ ] **Enumerated Parameters** - Named enum values (e.g., filter type: "LP", "HP", "BP")
- [ ] **Parameter Modulation** - Modulation input separate from automation (CLAP feature)

## Medium Priority - MIDI/Events

- [ ] **Full MIDI Event Types** - CC, pitch bend, aftertouch, program change, sysex
- [ ] **MIDI CC to Parameter Mapping** - Declarative CC-to-parameter binding
- [ ] **Note Expression / MPE** - Per-note tuning, pressure, slide for MPE controllers
- [ ] **MIDI 2.0 Support** - UMP message handling

## Medium Priority - Audio Configuration

- [ ] **Dynamic Bus Activation** - Runtime enable/disable of optional buses
- [ ] **Bus Arrangement Negotiation** - Host-plugin channel layout negotiation
- [ ] **Named Channel Layouts** - 5.1, 7.1, Atmos, ambisonics configurations

## Lower Priority - Advanced Features

- [ ] **Preset/Program Management** - Factory presets, user presets, preset enumeration
- [ ] **Offline/Render Mode** - Quality vs realtime flag in process context
- [ ] **Voice Info (Polyphony)** - Report active voice count for instruments
- [ ] **Track/Context Info** - Track name, color from host
- [ ] **GUI Timer Support** - Host-managed timers for UI updates
- [ ] **Undo Integration** - Host undo/redo hooks
- [ ] **Remote Control Hints** - Hardware controller mapping metadata

---

## Reference: Format Capabilities

### VST3
- IComponent, IEditController, IAudioProcessor interfaces
- ProcessContext with full transport info
- IParamValueQueue for sample-accurate automation
- Note expression system
- Unit/program system for presets

### CLAP
- First-class parameter modulation (separate from automation)
- Per-note/key/channel parameter control
- Voice info extension
- Track info extension
- Latency/tail as extensions

### AudioUnit
- AUParameter with groups
- fullState for persistence
- HostMusicalContextBlock, HostTransportStateBlock
- MIDI 2.0 support in modern APIs
