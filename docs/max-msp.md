# Max/MSP Externals

`mplug` can build Max/MSP signal externals through Cycling '74 `min-api`.

## Build

The Max path is opt-in and only downloads `min-api` when `MPLUG_BUILD_MAX=ON`.

```bash
cmake -S . -B build/max -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DMPLUG_BUILD_MAX=ON

cmake --build build/max --target MPlugGainMax
```

If you already have a local checkout of `min-api`, point `mplug` at it instead of using FetchContent:

```bash
cmake -S . -B build/max -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DMPLUG_BUILD_MAX=ON \
  -DMPLUG_MIN_API_DIR=/path/to/min-api
```

Artifacts are written to `build/.../out/max`.

Each Max target also generates a companion `.maxhelp` patcher next to the external:

```text
mplug.gain~.mxo
mplug.gain~.maxhelp
```

The help patch is generated from the plugin's parameter metadata and includes one `attrui` per visible parameter.

## Object Model

- Max targets are named `...Max`.
- The default Max object name is derived from `PLUGIN_ID` by dropping the first reverse-domain segment and appending `~`.
  `com.mplug.gain` becomes `mplug.gain~`.
- `MAX_NAME` overrides the default object name.
- Parameters are exposed as Max attributes only. No Max-specific editor UI is created in v1.

## Audio and MIDI Behavior

- Audio buses are flattened in declared order, then channel order within each bus.
- Optional buses still get fixed signal inlets. If they are unconnected, Max supplies silence.
- Flexible-channel plugins are intentionally rejected for Max v1.
- Plugins with `processesMidi()` get a `midievent` message that accepts raw MIDI bytes, e.g.:

```max
midievent 144 60 100
midievent 128 60 0
midievent 224 0 64
```

- Supported MIDI input messages in v1:
  note on/off, control change, pitch bend, poly aftertouch, and channel pressure.
- Unsupported/system messages are ignored.
- MIDI is input-only in v1. MIDI-only plugins and plugins that only generate MIDI are not exposed as Max externals.

## Deployment

`mplug` does not auto-install Max externals unless `MPLUG_MAX_DEPLOY_PATH` is set explicitly.

On macOS, a typical package path is:

```text
~/Documents/Max 9/Packages/<your-package>/externals
```

On Windows, use the `externals` folder inside your Max package and point `MPLUG_MAX_DEPLOY_PATH` there.

When deployment is enabled, `mplug` deploys the generated `.maxhelp` next to the external as well.

## Current Limits

- No editor window integration
- No `mpeevent`
- No outbound MIDI
- No MC/flexible-channel support
- No custom Max message API beyond `midievent`
