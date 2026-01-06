# Makefile Build Guide

The project includes a Makefile that provides convenient shortcuts for common CMake operations.

## Prerequisites

### macOS

```bash
# Xcode Command Line Tools includes make
xcode-select --install
```

### Linux

```bash
# Debian/Ubuntu
sudo apt install make ninja-build ccache

# Fedora
sudo dnf install make ninja-build ccache

# Arch
sudo pacman -S make ninja ccache
```

### Windows (Git Bash)

Building on Windows requires several tools. Run these commands from PowerShell (not Git Bash):

#### 1. Install GNU Make

```powershell
winget install ezwinports.make
```

#### 2. Install Ninja

```powershell
winget install Ninja-build.Ninja
```

#### 3. Install ccache (optional, speeds up rebuilds)

```powershell
winget install ccache
```

#### 4. Restart Git Bash

After installing, close and reopen Git Bash for the PATH changes to take effect. Verify the tools are available:

```bash
make --version
ninja --version
ccache --version  # if installed
```

#### Required: Visual Studio 2022

The Makefile automatically sets up the Visual Studio environment via `scripts/vscmake.cmd`. You need:

- Visual Studio 2022 (Community, Professional, or Enterprise)
- "Desktop development with C++" workload
- Windows SDK

The helper script `scripts/vscmake.cmd` finds your VS installation and configures the environment before running CMake.

## Available Targets

### Native Builds

| Target | Description |
|--------|-------------|
| `make debug` | Debug build (default) |
| `make release` | Release build |
| `make relwithdebinfo` | Release with debug info |
| `make minsize` | Minimum size release with LTO |

### Sanitizer Builds (macOS/Linux only)

| Target | Description |
|--------|-------------|
| `make asan` | Address Sanitizer build |
| `make tsan` | Thread Sanitizer build |
| `make rtsan` | Real-Time Sanitizer build |

### Web Builds (Emscripten)

| Target | Description |
|--------|-------------|
| `make web-debug` | WebAssembly debug build |
| `make web-release` | WebAssembly release build |

### Test Targets

| Target | Description |
|--------|-------------|
| `make test` | Run tests (debug, default) |
| `make test-release` | Run tests (release) |
| `make test-asan` | Run tests with Address Sanitizer |
| `make test-tsan` | Run tests with Thread Sanitizer |
| `make test-rtsan` | Run tests with Real-Time Sanitizer |

### Clean Targets

| Target | Description |
|--------|-------------|
| `make clean` | Clean debug build |
| `make clean-release` | Clean release builds |
| `make clean-sanitizers` | Clean sanitizer builds |
| `make clean-web` | Clean web builds |
| `make clean-all` | Clean all build directories |

## Options

### RUN Option

Use `RUN=1` to automatically launch MPlug Gain after building:

```bash
make debug RUN=1
make release RUN=1
```

This works cross-platform:
- **macOS**: Uses `open` to launch the .app bundle
- **Windows**: Uses `start` to launch the .exe
- **Linux**: Uses `xdg-open` to launch the executable

## Examples

```bash
# Quick debug build
make debug

# Release build and run
make release RUN=1

# Run all tests
make test

# Clean everything and rebuild
make clean-all
make debug

# Build with Address Sanitizer and test
make test-asan
```

## Troubleshooting

### "make: command not found"

GNU Make is not installed or not in your PATH. On Windows, restart Git Bash after installing via winget.

### "ninja: command not found" or CMake generator errors

Ninja is not installed. Install via `winget install Ninja-build.Ninja` and restart Git Bash.

### "ccache" errors on Windows

If you see errors about ccache not being found, either:
1. Install it: `winget install ccache`
2. Or reconfigure without it:
   ```bash
   rm -rf build/debug
   cmake --preset debug -DCMAKE_C_COMPILER_LAUNCHER="" -DCMAKE_CXX_COMPILER_LAUNCHER=""
   cmake --build --preset debug
   ```

### Visual Studio environment not found

The Makefile uses `scripts/vscmake.cmd` to set up the VS environment. If builds fail with compiler errors, ensure:
1. Visual Studio 2022 is installed
2. The "Desktop development with C++" workload is installed
3. You have a Windows SDK installed

### Chocolatey lock file error

If using Chocolatey and you see a lock file error, run as Administrator or delete the lock file mentioned in the error message.

## How It Works (Windows)

On Windows, the Makefile uses a helper script `scripts/vscmake.cmd` that:

1. Finds your Visual Studio installation using `vswhere`
2. Detects your CPU architecture (x64 or ARM64)
3. Runs `vcvarsall.bat` to set up the compiler environment
4. Executes CMake with the proper environment

This allows you to run `make` from Git Bash while still using the MSVC toolchain.
