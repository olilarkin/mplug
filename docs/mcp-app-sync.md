# MCP App Audio Synchronization - Analysis & Options

## Problem Statement
Multiple MCP apps (drum machine, bass synth) run in **isolated iframes** with separate `AudioContext` instances. We need them to share a synchronized transport so they play in time together - specifically, the step/beat position must be aligned.

## Target Environment
**Claude Desktop** - We cannot modify host code. Limited to MCP Apps SDK APIs.

## Core Challenge
Web Audio isolation means:
- Each iframe has its own `AudioContext.currentTime` clock
- These clocks are **not synchronized** across iframes
- `postMessage` between host and iframes has variable latency (5-50ms+)
- Cross-origin iframes may have degraded `performance.now()` precision (timing attack mitigations)

## Claude Desktop-Specific Constraints
In Claude Desktop, apps **cannot**:
- Communicate directly with other apps
- Broadcast state to other apps
- Add custom fields to host context
- Control when `hostContextChanged` fires

Apps **can**:
- Receive tool input from Claude (LLM orchestrates)
- Connect to external services (WebSocket, fetch)
- Use `performance.now()` for local timing

## Option 1: Ableton Link-Style Sync Server (Recommended)

**Inspired by Ableton Link** - apps share a beat timeline, not individual steps.

### How Ableton Link Works
- Peer-to-peer discovery (multicast UDP)
- Shared **beat timeline**: `{ startTime, tempo, quantum }`
- Each app calculates its own position: `beat = (now - startTime) * (tempo / 60)`
- Clock sync compensates for network latency
- Any app can propose tempo changes → all follow

### Web Adaptation: Sync Server

Since iframes can't do multicast, use a **WebSocket sync server**:

```
┌─────────────────────────────────┐
│ Sync Server (local or hosted)  │
│ Timeline: { startTime, tempo } │
│ Broadcasts to all connected    │
└───────────┬─────────────────────┘
            │ WebSocket
     ┌──────┴──────┐
     │             │
┌────▼────┐   ┌────▼────┐
│ Drum    │   │ Bass    │
│ Machine │   │ Synth   │
│ (iframe)│   │ (iframe)│
└─────────┘   └─────────┘
```

### Protocol
```typescript
// Server → Client: Timeline update
{ type: "timeline", startTime: 1234567890, tempo: 120, playing: true }

// Client → Server: Request tempo change
{ type: "setTempo", tempo: 140 }

// Client → Server: Request play/stop
{ type: "setPlaying", playing: true }

// Server broadcasts changes to ALL connected clients
```

### Client Implementation
```typescript
class SyncClient {
  private ws: WebSocket;
  private timeline = { startTime: 0, tempo: 120, playing: false };
  private serverTimeOffset = 0; // Clock sync compensation

  connect(url: string) {
    this.ws = new WebSocket(url);
    this.ws.onmessage = (e) => this.handleMessage(JSON.parse(e.data));
    // Perform clock sync on connect
    this.syncClock();
  }

  private syncClock() {
    // NTP-style: measure round-trip and estimate server time offset
    const t1 = performance.now();
    this.ws.send(JSON.stringify({ type: "ping", t1 }));
    // Server responds with { type: "pong", t1, serverTime }
    // Client calculates offset on response
  }

  getCurrentBeat(): number {
    if (!this.timeline.playing) return 0;
    const serverNow = performance.now() + this.serverTimeOffset;
    const elapsed = serverNow - this.timeline.startTime;
    return (elapsed / 1000) * (this.timeline.tempo / 60);
  }

  setTempo(tempo: number) {
    this.ws.send(JSON.stringify({ type: "setTempo", tempo }));
  }
}
```

### Server Implementation (Node.js)
```typescript
const wss = new WebSocketServer({ port: 8765 });
let timeline = { startTime: 0, tempo: 120, playing: false };

wss.on('connection', (ws) => {
  // Send current timeline to new client
  ws.send(JSON.stringify({ type: "timeline", ...timeline }));

  ws.on('message', (data) => {
    const msg = JSON.parse(data);
    if (msg.type === "setTempo") {
      // Preserve beat position when changing tempo
      const currentBeat = getCurrentBeat();
      timeline.tempo = msg.tempo;
      timeline.startTime = Date.now() - (currentBeat / msg.tempo * 60 * 1000);
      broadcast({ type: "timeline", ...timeline });
    }
    if (msg.type === "setPlaying") {
      timeline.playing = msg.playing;
      if (msg.playing) timeline.startTime = Date.now();
      broadcast({ type: "timeline", ...timeline });
    }
    if (msg.type === "ping") {
      ws.send(JSON.stringify({ type: "pong", t1: msg.t1, serverTime: Date.now() }));
    }
  });
});

function broadcast(msg: object) {
  const data = JSON.stringify(msg);
  wss.clients.forEach(client => client.send(data));
}
```

### Sync Accuracy
- WebSocket latency: ~1-5ms local, ~20-100ms remote
- Clock sync compensation: reduces to ~2-10ms accuracy
- Good enough for musical sync (MIDI clock is 24 ppqn ≈ 20ms at 120 BPM)

### Deployment Options
1. **Local server** - User runs sync server locally (best latency)
2. **Hosted service** - Shared sync server (convenient, more latency)
3. **Embedded in MCP server** - Sync server runs alongside MCP server

---

## Option 2: Host-Broadcast Step Position (Current Partial Solution)
**How it works:** Host broadcasts current step via `setHostContext({ step: N })`

**Problems:**
- Message latency causes audible drift/jitter
- Not sample-accurate
- Each app's audio scheduled from different reference points

**Verdict:** Good for UI sync (playhead display), **not sufficient for audio sync**

---

## Option 2: Shared Start Time + Local Calculation
**How it works:**
1. Host broadcasts `{ startTime: performance.now(), tempo: 120, playing: true }`
2. Each app calculates current beat: `beat = (performance.now() - startTime) * (tempo / 60000)`
3. Apps schedule their own audio relative to this calculated beat

**Implementation:**
```typescript
// Host broadcasts once when play starts
setHostContext({
  transportStartTime: performance.now(),
  tempo: 120,
  playing: true
});

// Each app calculates its own position
function getCurrentBeat(): number {
  const elapsed = performance.now() - transportStartTime;
  return (elapsed / 1000) * (tempo / 60); // beats
}
```

**Pros:**
- No per-step messages needed
- Apps self-synchronize to shared reference
- Lower latency than broadcasting every step

**Cons:**
- `performance.now()` may differ across cross-origin iframes
- Clock drift over time (minor, <1ms per minute typically)
- Still not sample-accurate

**Verdict:** Best achievable sync for isolated iframes

---

## Option 3: Single Shared Audio Engine (Architectural Change)
**How it works:** One "master" MCP app hosts all audio engines, others are UI-only

```
┌─────────────────────────────────────┐
│ Master Audio App (single iframe)   │
│ - Hosts drum machine WASM          │
│ - Hosts bass synth WASM            │
│ - Single AudioContext              │
│ - Single sequencer/clock           │
└─────────────────────────────────────┘
         ↑ Parameters
┌────────┴────────┐  ┌────────────────┐
│ Drum UI (iframe)│  │ Bass UI (iframe)│
│ - UI only       │  │ - UI only       │
│ - Sends params  │  │ - Sends params  │
└─────────────────┘  └─────────────────┘
```

**Pros:**
- Perfect sample-accurate sync (single clock)
- Single audio thread, efficient

**Cons:**
- Requires architectural change to MCP apps
- UI apps need to communicate with audio app (back to postMessage latency for UI updates)
- More complex implementation

**Verdict:** Perfect sync, but significant rearchitecture

---

## Option 4: Web MIDI Clock (If Available)
**How it works:** Use MIDI clock messages (24 ppqn) over WebMIDI

**Problems:**
- Requires user permission for MIDI
- Iframes may not share MIDI access
- Adds complexity

**Verdict:** Not practical for MCP apps

---

## Option 5: SharedArrayBuffer (If Same-Origin)
**How it works:** Share audio timing data via SharedArrayBuffer between workers

**Problems:**
- Requires same-origin and specific headers (COOP/COEP)
- MCP apps likely cross-origin or sandboxed
- Complex implementation

**Verdict:** Not available in typical MCP app setup

---

## Recommended Approach: Phased Implementation

### Phase 1: Ableton Link-Style Sync Server

**Goal:** ~2-10ms sync accuracy - good enough for musical sync.

**Implementation:**

1. **Add sync server to MCP server process**
   - WebSocket server runs alongside the MCP stdio server
   - Same process = easy to deploy, single `npm start`
   - Port 8765 (or configurable)

2. **Add sync client to mcp-app-base.ts**
   - Connect to sync server on audio init
   - Receive timeline updates
   - Calculate local beat position
   - Expose `getCurrentBeat()` for apps

3. **Update drum machine to use sync client**
   - Sequencer uses `getCurrentBeat()` for timing
   - UI tempo control sends changes to sync server
   - Play/stop broadcasts via sync server

4. **Test with second instrument app**
   - Create simple bass sequencer MCP app
   - Verify they stay in sync

### Phase 2: Single Audio Engine (If Needed)

Only if Phase 1 sync isn't tight enough:
- Refactor to "audio host" + "UI satellite" pattern
- One app owns all AudioContexts
- Other apps are pure UI via postMessage

---

## Key Files to Modify

### New Files
- `src/formats/mcp_app/server/sync-server.ts` - WebSocket sync server
- `src/formats/mcp_app/app/base/sync-client.ts` - Client for apps

### Modified Files
1. `src/formats/mcp_app/server/main.ts`
   - Start sync server alongside MCP server

2. `src/formats/mcp_app/app/base/mcp-app-base.ts`
   - Add SyncClient integration
   - Add `getCurrentBeat()` method
   - Connect to sync server on init

3. `src/formats/mcp_app/app/wclap-processor.ts`
   - Option A: Receive timeline from main thread, calculate beat internally
   - Option B: Keep internal sequencer, sync on play start

4. `examples/drums/ui/mcp-app.ts`
   - Transport controls use sync client instead of local state
   - Playhead uses `getCurrentBeat()` for position

---

## Verification

1. **Unit test sync accuracy**
   - Measure beat position drift between two apps over 1 minute
   - Target: <10ms drift

2. **Manual test**
   - Open drum machine + bass synth
   - Start playback, verify they stay in sync
   - Change tempo, verify both update

3. **Latency test**
   - Measure round-trip latency of sync server
   - Verify clock sync compensation works

---

## Decision: Sync Server Location

**Embedded in MCP server process** - Runs alongside the MCP stdio server in the same Node.js process. Single `npm start`, simplest deployment.
