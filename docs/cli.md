# Command-Line Interface

MPlug plugins can be built as standalone command-line tools for headless operation, scripting, batch processing, and AI agent integration via MCP.

## Building CLI Targets

CLI targets are automatically generated for each plugin. Build with CMake:

```bash
cmake --preset debug && cmake --build --preset debug
```

CLI executables are output to `build/debug/out/`:
- `MPlugGainCli`
- `MPlugSynthCli`
- `MPlugMonoToStereoCli`
- `MPlugWClapHostCli`
- etc.

## Usage

```
Usage: <plugin>-cli [options] <command>

Commands:
  --help                     Show help
  --info                     Show plugin information
  --list-params              List all parameters with info
  --list-buses               List input/output buses
  --get-param <index>        Get parameter value
  --set-param <index> <val>  Set parameter value
  --process <in> <out>       Process audio file (WAV)
  --interactive              Enter interactive REPL mode
  --realtime                 Run with realtime audio I/O
  --mcp                      Run as MCP server (for LLM agents)

Options:
  --sample-rate <rate>       Sample rate for processing (default: 48000)
  --block-size <size>        Block size for processing (default: 512)
  --param <idx>=<value>      Set initial parameter value (can repeat)
  --midi-file <path>         MIDI file for realtime playback
  --wclap <path>             Load WCLAP plugin (WCLAP host only)
```

## Commands

### --info

Display plugin metadata including name, bus configuration, and parameters:

```bash
$ ./MPlugGainCli --info
Plugin: MPlug Gain

Input buses: 1
  [0] Input (2 ch)

Output buses: 1
  [0] Output (2 ch)

Parameters: 1
  [0] Gain = 0 (range: -60 - 12, default: 0)
```

### --list-params

List all parameters with detailed information:

```bash
$ ./MPlugSynthCli --list-params
[0] Frequency
    Value:   440
    Range:   20 - 2000
    Default: 440
    Unit:    Hz
[1] Amplitude
    Value:   50
    Range:   0 - 100
    Default: 50
    Unit:    %
[2] Gate
    Value:   0
    Range:   0 - 1
    Default: 0
    Unit:    generic
```

### --list-buses

List audio bus configuration:

```bash
$ ./MPlugSidechainCompressorCli --list-buses
Input buses:
  [0] Input - 2 channels
  [1] Sidechain - 2 channels
Output buses:
  [0] Output - 2 channels
```

### --get-param / --set-param

Get or set individual parameter values:

```bash
$ ./MPlugGainCli --get-param 0
Gain = 0

$ ./MPlugGainCli --set-param 0 -6
Gain = -6

$ ./MPlugGainCli --get-param 0
Gain = -6
```

### --process

Process a WAV file through the plugin:

```bash
$ ./MPlugGainCli --param 0=-6 --process input.wav output.wav
Processing input.wav -> output.wav
Sample rate: 48000 Hz
Channels: 2
Frames: 240000
Duration: 5.00 seconds
Done.
```

### --interactive

Enter an interactive REPL for real-time parameter control:

```bash
$ ./MPlugGainCli --interactive
MPlug Gain interactive mode. Type 'help' for commands, 'quit' to exit.

> help
Available commands:
  info                Show plugin info
  list                List all parameters
  get <index>         Get parameter value
  set <index> <value> Set parameter value
  quit                Exit

> set 0 -12
Gain = -12

> quit
```

### --realtime

Run with realtime audio I/O for live monitoring:

```bash
$ ./MPlugSynthCli --realtime
[Audio] Using device: MacBook Pro Speakers
Realtime mode. Commands: note-on, note-off, note, set, midi, seek, quit

> note-on 60 100
Note on: 60 vel=100 ch=0

> note-off 60
Note off: 60 ch=0

> note 72 80 500
Playing note 72 vel=80 for 500ms

> set 0 880
Frequency = 880

> quit
```

With MIDI file playback:

```bash
$ ./MPlugSynthCli --realtime --midi-file song.mid
[Audio] Using device: MacBook Pro Speakers
[MIDI] Loaded song.mid: 1245 events, 180.5 seconds
Realtime mode with MIDI playback. Commands: seek, set, quit

> seek 30
Seeking to 30.0 seconds

> quit
```

## MCP Server Mode

The `--mcp` flag runs the CLI as an [MCP (Model Context Protocol)](https://modelcontextprotocol.io/) server, enabling LLM agents like Claude to control plugins programmatically.

### Starting the Server

```bash
$ ./MPlugSynthCli --mcp
MCP server ready. Waiting for JSON-RPC messages on stdin...

To use with Claude Code, add to ~/.claude.json:
  "mcpServers": {
    "mplug": { "command": "/path/to/MPlugSynthCli", "args": ["--mcp"] }
  }

To use with Claude Desktop, add to:
  macOS: ~/Library/Application Support/Claude/claude_desktop_config.json
  Windows: %APPDATA%\Claude\claude_desktop_config.json

  "mcpServers": {
    "mplug": { "command": "/path/to/MPlugSynthCli", "args": ["--mcp"] }
  }

Press Ctrl+C to exit.
```

### Configuration

#### Claude Code

Add to `~/.claude.json`:

```json
{
  "mcpServers": {
    "mplug-synth": {
      "command": "/path/to/MPlugSynthCli",
      "args": ["--mcp"]
    },
    "mplug-gain": {
      "command": "/path/to/MPlugGainCli",
      "args": ["--mcp", "--param", "0=-6"]
    }
  }
}
```

#### Claude Desktop

Add to the config file:
- **macOS**: `~/Library/Application Support/Claude/claude_desktop_config.json`
- **Windows**: `%APPDATA%\Claude\claude_desktop_config.json`

```json
{
  "mcpServers": {
    "mplug-synth": {
      "command": "/path/to/MPlugSynthCli",
      "args": ["--mcp"]
    }
  }
}
```

### Available MCP Tools

| Tool | Description | Parameters |
|------|-------------|------------|
| `get_plugin_info` | Get plugin metadata | none |
| `list_parameters` | List all parameters with values, ranges, units | none |
| `get_parameter` | Get single parameter value | `index` (integer) |
| `set_parameter` | Set parameter value | `index` (integer), `value` (number) |
| `list_buses` | List audio bus configuration | none |
| `process_audio` | Process WAV file | `input` (string), `output` (string) |
| `note_on` | Trigger MIDI note on | `note` (integer), `velocity?`, `channel?` |
| `note_off` | Trigger MIDI note off | `note` (integer), `channel?` |
| `load_wclap` | Load WCLAP plugin (WCLAP host only) | `path` (string) |

### Protocol

The MCP server uses JSON-RPC 2.0 over stdio with newline-delimited messages.

**Example session:**

```
→ {"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05"}}
← {"jsonrpc":"2.0","id":1,"result":{"protocolVersion":"2024-11-05","capabilities":{"tools":{}},"serverInfo":{"name":"MPlug CLI","version":"1.0.0"}}}

→ {"jsonrpc":"2.0","id":2,"method":"tools/list"}
← {"jsonrpc":"2.0","id":2,"result":{"tools":[...]}}

→ {"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"get_plugin_info"}}
← {"jsonrpc":"2.0","id":3,"result":{"content":[{"type":"text","text":"{\"name\":\"MPlug Synth\",\"inputBuses\":0,\"outputBuses\":1,\"parameterCount\":3}"}]}}

→ {"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"name":"set_parameter","arguments":{"index":0,"value":880}}}
← {"jsonrpc":"2.0","id":4,"result":{"content":[{"type":"text","text":"{\"index\":0,\"name\":\"Frequency\",\"value\":880}"}]}}
```

### Tool Response Format

All tool responses follow the MCP content format:

```json
{
  "content": [
    {
      "type": "text",
      "text": "{\"name\": \"Frequency\", \"value\": 880}"
    }
  ],
  "isError": false
}
```

The `text` field contains JSON with the tool-specific response data.

### Error Handling

Errors are returned with `isError: true`:

```json
{
  "content": [
    {
      "type": "text",
      "text": "Error: Parameter index out of range: 99"
    }
  ],
  "isError": true
}
```

## Creating CLI Entry Points

CLI entry points are auto-generated by CMake. Use the `MPlugCli` function:

```cmake
include(MPlugCli)

MPlugCli(
  TARGET MyPluginCli
  PLUGIN_HEADER src/my_plugin.h
  PLUGIN_CLASS MyPlugin
)
```

This generates an entry point file that includes:

```cpp
#include "src/my_plugin.h"
#include "mplug_cli_main.h"

MPLUG_CLI(MyPlugin)
```

## Implementation Details

The CLI is implemented in header-only files:

- `src/formats/cli/mplug_cli_adapter.h` - Plugin adapter with audio/MIDI processing
- `src/formats/cli/mplug_cli_main.h` - Argument parsing and command dispatch
- `src/formats/cli/mplug_mcp_server.h` - MCP JSON-RPC 2.0 protocol handler
- `src/formats/cli/mplug_mcp_tools.h` - MCP tool registration

### Dependencies

- **CHOC** - Audio file I/O, MIDI, JSON, realtime audio (RtAudio)
- No additional dependencies required
