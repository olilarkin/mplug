# Makefile Build Guide

The project includes a Makefile that provides convenient shortcuts for common CMake operations.

## Prerequisites

### Installing GNU Make

The Makefile requires GNU Make. Installation varies by platform:

#### macOS
```bash
# Already included with Xcode Command Line Tools
xcode-select --install
```

#### Windows

**Option 1: Chocolatey** (run as Administrator)
```powershell
choco install make
```

**Option 2: Scoop** (from PowerShell, not Git Bash)
```powershell
scoop install make
```

**Option 3: winget**
```powershell
winget install GnuWin32.Make
```

**Option 4: MSYS2**
If you have MSYS2 installed, make is available at `/usr/bin/make`.

#### Linux
```bash
# Debian/Ubuntu
sudo apt install make

# Fedora
sudo dnf install make

# Arch
sudo pacman -S make
```

## Available Targets

### Native Builds

| Target | Description |
|--------|-------------|
| `make debug` | Debug build (default) |
| `make release` | Release build |
| `make relwithdebinfo` | Release with debug info |
| `make minsize` | Minimum size release with LTO |

### Sanitizer Builds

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
GNU Make is not installed or not in your PATH. See the installation instructions above.

### Chocolatey lock file error on Windows
If you see a lock file error, run as Administrator or delete the lock file mentioned in the error message, then retry.

### "start" command not working on Windows
Ensure you're using Git Bash or a Windows command prompt. The Makefile detects Windows via the `OS` environment variable.
