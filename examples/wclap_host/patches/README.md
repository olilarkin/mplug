# wclap-bridge Patches

This directory contains patches applied to the wclap-bridge dependency during CMake configuration.

## wclap-plugin-patched.h

### Problem: Struct Padding Mismatch Between WASM32 and Native 64-bit

When hosting WASM plugins on a 64-bit native host, the `wclap_param_info` struct has different layouts depending on how the WASM module was compiled:

**Native struct layout (with padding):**
```
offset 0:    id (4 bytes)
offset 4:    flags (4 bytes)
offset 8:    cookie (4 bytes - WASM pointer)
offset 12:   [4 bytes padding for double alignment]
offset 16:   name[256]
offset 272:  module[1024]
offset 1296: min_value (double)
offset 1304: max_value (double)
offset 1312: default_value (double)
```

**Packed WASM layout (no padding):**
```
offset 0:    id (4 bytes)
offset 4:    flags (4 bytes)
offset 8:    cookie (4 bytes - WASM pointer)
offset 12:   name[256]
offset 268:  module[1024]
offset 1292: min_value (double)
offset 1300: max_value (double)
offset 1308: default_value (double)
```

The 4-byte difference in the doubles' offsets causes the host to read garbage values (denormalized doubles like `1.59e-314`) when using native struct member offsets on a packed WASM layout.

### Affected Plugins

- **Emscripten-compiled plugins** (like MPlug WCLAP builds): Use the native layout with padding
- **Other WASM compilers** (like the JSFX-to-WCLAP toolchain): Use the packed layout without padding

### Solution: Auto-Detection

The patch modifies `params_get_info()` to:

1. First attempt to read using native struct member offsets
2. Validate if the resulting double values look reasonable (not denormalized garbage)
3. If values are invalid, fall back to reading at explicit packed offsets

```cpp
auto isValidParamValue = [](double v) {
    if (!std::isfinite(v)) return false;
    if (v == 0.0) return true;
    return std::abs(v) > 1e-300 && std::abs(v) < 1e100;
};
```

This allows the host to work with both Emscripten-built plugins and plugins from other toolchains without requiring recompilation of either.

### Application

The patch is applied automatically during CMake configuration via `file(WRITE)` after FetchContent populates wclap-bridge. See `CMakeLists.txt` in the parent directory.
