# MCP App WCLAP Target

MCP Apps are audio plugins compiled to WebAssembly and wrapped as MCP servers
with interactive HTML UIs. They run in Claude Desktop, providing AI-controllable
audio processing and synthesis.

## Architecture Overview

```
┌─────────────────────────────────────────────────────────────┐
│ Claude Desktop                                               │
│  ┌─────────────┐    stdio     ┌──────────────────────────┐  │
│  │   Claude    │◄────────────►│   MCP Server (Node.js)   │  │
│  │             │              │   - Tool: control plugin │  │
│  │             │              │   - Resource: HTML UI    │  │
│  └─────────────┘              └──────────────────────────┘  │
│         │                                │                   │
│         │ renders                        │ serves            │
│         ▼                                ▼                   │
│  ┌─────────────────────────────────────────────────────────┐ │
│  │                    iframe                                │ │
│  │  ┌─────────────────────────────────────────────────────┐ │ │
│  │  │  mcp-app.html (self-contained)                      │ │ │
│  │  │  ┌─────────────┐  ┌───────────────────────────────┐ │ │ │
│  │  │  │ UI (sliders │  │ AudioWorklet                  │ │ │ │
│  │  │  │  keyboard)  │  │ ┌───────────────────────────┐ │ │ │ │
│  │  │  └─────────────┘  │ │ WCLAP Host (JS)           │ │ │ │ │
│  │  │        │          │ │ ┌───────────────────────┐ │ │ │ │ │
│  │  │        │ postMsg  │ │ │ CLAP Plugin (WASM)    │ │ │ │ │ │
│  │  │        ▼          │ │ └───────────────────────┘ │ │ │ │ │
│  │  │  ┌─────────────┐  │ └───────────────────────────┘ │ │ │ │
│  │  │  │ Main Thread │◄─┤                               │ │ │ │
│  │  │  │ (params,    │  └───────────────────────────────┘ │ │ │
│  │  │  │  MIDI)      │                                    │ │ │
│  │  │  └─────────────┘                                    │ │ │
│  │  └─────────────────────────────────────────────────────┘ │ │
│  └─────────────────────────────────────────────────────────┘ │
└─────────────────────────────────────────────────────────────┘
```

## Components

### Plugin (C++)
Your audio plugin using the MPlug framework. Compiled to WASM via Emscripten
with CLAP format bindings.

### WCLAP Host (TypeScript)
Minimal CLAP host implementation in JavaScript that:
- Loads and instantiates the WASM plugin
- Routes audio through the plugin
- Handles parameter changes and MIDI events

### AudioWorklet Processor
Runs the WCLAP host in the audio thread for real-time processing.
Communicates with main thread via MessagePort.

### MCP Server (TypeScript)
Node.js server implementing the MCP protocol:
- Exposes a tool for controlling plugin parameters
- Returns the HTML UI as a resource
- Supports stdio (Claude Desktop) and HTTP transports

### HTML UI
Self-contained single-file HTML with:
- Parameter sliders (auto-generated from plugin metadata)
- Virtual keyboard (for instruments)
- Test oscillator / microphone input (for effects)
- Embedded WASM (base64 encoded)

## Build Process

1. **Compile plugin to WASM**: `mplug_add_wclap()` creates `.wclap` bundle
2. **Extract parameters**: Native program reads plugin metadata → JSON
3. **Generate config**: Base64-encode WASM + embed in JavaScript
4. **Copy sources**: TypeScript files for app and server
5. **Bundle**: Vite builds single-file HTML, Bun builds server

## File Structure

```
PluginName.mcp-app/
├── app/
│   ├── mcp-app.html          # UI template
│   ├── mcp-app.ts            # App client
│   ├── wclap-host.ts         # WASM plugin host
│   ├── wclap-processor.ts    # AudioWorklet processor
│   └── plugin-config.js      # Generated: WASM + metadata
├── server/
│   ├── server.ts             # MCP server implementation
│   └── main.ts               # Entry point
├── dist/                     # Built output
│   ├── index.js              # Server executable
│   └── app/mcp-app.html      # Bundled UI
└── package.json
```

## CMake Usage

```cmake
mplug_add_wclap(MyPluginWClap ...)

mplug_add_mcp_app(MyPluginMcpApp
  WCLAP_TARGET MyPluginWClap
  PLUGIN_CLASS MyPlugin
  PLUGIN_HEADER src/my_plugin.h
  PLUGIN_ID "com.example.myplugin"
  PLUGIN_NAME "My Plugin"
  DESCRIPTION "Description for Claude"
  FEATURES "audio-effect"  # or "instrument"
)
```

## Claude Desktop Configuration

```json
{
  "mcpServers": {
    "my-plugin": {
      "command": "node",
      "args": ["/path/to/MyPlugin.mcp-app/dist/index.js", "--stdio"]
    }
  }
}
```

## Testing

See the `.claude/skills/test-mcp-app/` skill for instructions on testing
MCP Apps during development using MCP Inspector and browser-based testing.
