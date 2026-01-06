# UI Parameter Flow Design

This document captures requirements and format-specific details for implementing bidirectional parameter communication when plugin editors/UIs are added to MPlug.

## Overview

Audio plugin parameters flow in two directions:

1. **Host → Plugin**: Automation playback, preset loading, host UI controls
2. **Plugin UI → Host**: User interacts with plugin's editor controls

The first direction is implemented in all MPlug adapters. The second requires additional infrastructure.

## Requirements for UI → Host Flow

When a user interacts with a plugin's UI (e.g., dragging a knob), the plugin must:

1. **Notify gesture start** - Allows host to begin automation recording (touch/latch modes)
2. **Send value changes** - The actual parameter value updates
3. **Notify gesture end** - Allows host to finalize automation recording
4. **Prevent feedback loops** - UI-initiated changes must not trigger UI update callbacks

## Plugin-Side API (To Be Designed)

MPlug needs a plugin-facing API for editors to communicate parameter changes:

```cpp
// Conceptual API - not yet implemented
class EditorHost
{
public:
  void beginParameterGesture(ParameterIndex index);
  void setParameterFromEditor(ParameterIndex index, double value);
  void endParameterGesture(ParameterIndex index);
};
```

Each format adapter would implement this interface using format-specific mechanisms.

## Format-Specific Implementation Details

### AUv3

AUv3 uses `AUParameterObserverToken` for feedback prevention:

```objc
// Obtain token during setup
mToken = [mParameterTree tokenByAddingParameterObserver:^(AUParameterAddress addr, AUValue val) {
  // Called when HOST changes parameter (for UI refresh)
}];

// When UI changes a value - use originator to prevent callback loop
[param setValue:value originator:mToken];

// For automation touch/release events
[param setValue:value originator:mToken atHostTime:0
        eventType:AUParameterAutomationEventTypeTouch];  // or Release
```

Key points:
- The token obtained from `tokenByAddingParameterObserver:` identifies "us"
- Passing this token as `originator` prevents our observer from being called
- Without proper token setup, feedback loops can occur

References:
- [Apple: setValue(_:originator:)](https://developer.apple.com/documentation/audiotoolbox/auparameter/setvalue(_:originator:))
- [Apple: token(byAddingParameterObserver:)](https://developer.apple.com/documentation/audiotoolbox/auparameternode/token(byaddingparameterobserver:))

### VST3

VST3 uses `IComponentHandler` interface:

```cpp
// In controller, when UI changes parameter:
componentHandler->beginEdit(paramId);      // Gesture start
componentHandler->performEdit(paramId, normalizedValue);  // Value change
componentHandler->endEdit(paramId);        // Gesture end
```

The `IComponentHandler` is provided by the host to the controller during initialization.

### CLAP

CLAP parameters are simpler - the plugin owns parameter state:

```cpp
// Plugin updates its internal state directly
// Then schedules a parameter change event in process() output:
clap_event_param_value event = {
  .header = { .type = CLAP_EVENT_PARAM_VALUE, ... },
  .param_id = paramId,
  .value = newValue
};
out_events->try_push(out_events, &event.header);
```

CLAP also supports gesture events:
- `CLAP_EVENT_PARAM_GESTURE_BEGIN`
- `CLAP_EVENT_PARAM_GESTURE_END`

### AudioUnit v2

AU v2 uses `AUParameterListenerNotify`:

```cpp
// Notify listeners (including host) of parameter change
AudioUnitParameter param = { mAudioUnit, paramId, kAudioUnitScope_Global, 0 };
AUParameterListenerNotify(NULL, NULL, &param);
```

Or set the parameter directly which notifies listeners:
```cpp
AudioUnitSetParameter(mAudioUnit, paramId, kAudioUnitScope_Global, 0, value, 0);
```

### Standalone App

The standalone app adapter uses a lock-free FIFO queue:

```cpp
// UI thread pushes changes
mParameterChangeQueue.push({paramIndex, newValue});

// Audio thread pops and applies in process()
ParameterChange change;
while (mParameterChangeQueue.pop(change)) {
  mPlugin.setParameter(change.index, change.value);
}
```

No gesture tracking needed for standalone - there's no host automation.

## Implementation Checklist

When implementing editor support:

- [ ] Design `EditorHost` interface in `mplug_plugin.h`
- [ ] Implement `EditorHost` in each format adapter:
  - [ ] AUv3: Set up observer token, implement setValue with originator
  - [ ] VST3: Store and use IComponentHandler
  - [ ] CLAP: Schedule parameter events in output
  - [ ] AU v2: Use AUParameterListenerNotify
  - [ ] App: Already implemented via FIFO
- [ ] Add gesture tracking (begin/end) for automation recording
- [ ] Test automation recording in each host
- [ ] Test feedback prevention (no infinite loops)

## Current Status

As of this writing, MPlug plugins are headless (no UI). The parameter notification methods were removed from the AUv3 adapter because:

1. The implementation was incomplete (observer token never set up)
2. No plugin-side API exists to call them
3. Dead/broken code violates MPlug's clean codebase philosophy

When editor support is added, implement this properly across all formats simultaneously.
