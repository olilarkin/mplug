# WCLAP (WebAssembly CLAP) Support

WCLAP is a CLAP plugin compiled to WebAssembly. MPlug supports building plugins as WCLAP targets for browser-based hosts and sandboxed native execution via wclap-bridge.

## Benefits

- **Truly portable**: Single binary runs on all native architectures and browsers
- **Sandboxed execution**: Risk-free plugin installation for native DAWs
- **Same source code**: No WCLAP-specific plugin code required

## Requirements

- **Emscripten SDK**: Install from https://emscripten.org/docs/getting_started/downloads.html
- Activate Emscripten before building: `source /path/to/emsdk/emsdk_env.sh`

## Building WCLAP Plugins

### Using Make

```bash
# Debug build (with DWARF debug symbols)
make wclap-debug

# Release build (optimized, ~42KB for MPlugGain)
make wclap-release
```

### Using CMake Directly

```bash
# Configure with Emscripten
emcmake cmake -B build/wclap -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DMPLUG_BUILD_WCLAP=ON \
  -DMPLUG_BUILD_EXAMPLES=ON \
  -DMPLUG_BUILD_TESTS=OFF

# Build
cmake --build build/wclap
```

## Output Structure

WCLAP plugins are output as:
```
build/wclap-{debug,release}/out/{PluginName}.wclap/
  module.wasm          # The WebAssembly module
```

The `.wclap` folder can be distributed as-is or archived:
```bash
cd build/wclap-release/out/MPlugGain.wclap
tar -czvf MPlugGain.wclap.tar.gz module.wasm
```

## Adding WCLAP to Your Plugin

In your plugin's `CMakeLists.txt`:

```cmake
if(MPLUG_BUILD_WCLAP)
  mplug_add_wclap(MyPluginWClap
    PLUGIN_CLASS MyPlugin
    PLUGIN_HEADER src/my_plugin.h
    PLUGIN_ID "com.example.myplugin"
    VENDOR "Example"
    VERSION "1.0.0"
    DESCRIPTION "My awesome plugin"
    FEATURES "audio-effect" "stereo"
    SOURCES
      src/my_plugin.h
      src/my_plugin.cpp
  )
endif()
```

## Debugging

Debug builds include DWARF symbols for source-level debugging in Chrome DevTools:

1. Install the [C/C++ DevTools Support (DWARF)](https://chromewebstore.google.com/detail/pdcpmagijalfljmkmjngeonclgbbannb) Chrome extension
2. Build with `make wclap-debug`
3. Open DevTools (F12) and go to Sources tab
4. Find your source files under `file://` paths
5. Set breakpoints and debug as normal

## Testing in Browser

Use the [browser-test-host](https://github.com/WebCLAP/browser-test-host):

```bash
# Clone and setup
git clone https://github.com/WebCLAP/browser-test-host
cd browser-test-host
git submodule update --init --recursive

# Copy your plugin
cp /path/to/MPlugGain.wclap.tar.gz plugin/

# Start server
python3 server.py 8080

# Open in browser
open "http://localhost:8080/?module=plugin/MPlugGain.wclap.tar.gz"
```

## Technical Details

### Exports

WCLAP modules export:
- `clap_entry` - CLAP plugin entry point
- `malloc` - Memory allocation for host

### Build Flags

Key Emscripten flags used:
- `-sSTANDALONE_WASM` - Pure WASM, no JavaScript glue
- `-sPURE_WASI` - Target WASI interface
- `-msimd128` - Enable SIMD optimizations
- `-fno-exceptions` - No C++ exceptions (smaller code)
- `--export-table` - Export function table for indirect calls

### Size Comparison (MPlugGain)

| Build Type | Size |
|------------|------|
| Debug | ~530KB |
| Release | ~42KB |

## Limitations

- No GUI support in WCLAP (web UI handled by host)
- MIDI support requires host implementation
- Some C++ features may not work in WASM environment

## Resources

- [WebCLAP Organization](https://github.com/WebCLAP)
- [wclap-cpp](https://github.com/WebCLAP/wclap-cpp) - Reference implementation
- [browser-test-host](https://github.com/WebCLAP/browser-test-host) - Browser testing
- [wclap-bridge](https://github.com/WebCLAP/wclap-bridge) - Native DAW bridge
