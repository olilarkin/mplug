# MPlug Makefile - Convenience wrapper for CMake presets

# Detect OS for platform-specific commands
ifeq ($(OS),Windows_NT)
    OPEN_CMD = start ""
    APP_EXT = .exe
    APP_PATH = build/$(1)/out/MPlug Gain$(APP_EXT)
    # Use helper script to set up VS environment
    CMAKE_CMD = cmd //c "scripts\vscmake.cmd"
else
    UNAME_S := $(shell uname -s)
    ifeq ($(UNAME_S),Darwin)
        OPEN_CMD = open
        APP_PATH = build/$(1)/out/MPlug Gain.app
    else
        OPEN_CMD = xdg-open
        APP_EXT =
        APP_PATH = build/$(1)/out/MPlug Gain$(APP_EXT)
    endif
    CMAKE_CMD = cmake
endif

# Run option (use RUN=1 to launch MPlug Gain after build)
ifdef RUN
define run_app
	$(OPEN_CMD) "$(APP_PATH)"
endef
else
define run_app
endef
endif

# Native builds
.PHONY: debug release relwithdebinfo minsize

debug:
	$(CMAKE_CMD) --preset debug
	$(CMAKE_CMD) --build --preset debug
	$(call run_app,debug)

release:
	$(CMAKE_CMD) --preset release
	$(CMAKE_CMD) --build --preset release
	$(call run_app,release)

relwithdebinfo:
	$(CMAKE_CMD) --preset relwithdebinfo
	$(CMAKE_CMD) --build --preset relwithdebinfo
	$(call run_app,relwithdebinfo)

minsize:
	$(CMAKE_CMD) --preset minsize
	$(CMAKE_CMD) --build --preset minsize
	$(call run_app,minsize)

# Sanitizer builds
.PHONY: asan tsan rtsan

asan:
	$(CMAKE_CMD) --preset asan
	$(CMAKE_CMD) --build --preset asan

tsan:
	$(CMAKE_CMD) --preset tsan
	$(CMAKE_CMD) --build --preset tsan

rtsan:
	$(CMAKE_CMD) --preset rtsan
	$(CMAKE_CMD) --build --preset rtsan

# Web builds (Emscripten)
.PHONY: web-debug web-release

web-debug:
	emcmake cmake -B build/web-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
	$(CMAKE_CMD) --build build/web-debug

web-release:
	emcmake cmake -B build/web-release -G Ninja -DCMAKE_BUILD_TYPE=Release
	$(CMAKE_CMD) --build build/web-release

# WCLAP builds (WebAssembly CLAP - requires Emscripten)
.PHONY: wclap-debug wclap-release

wclap-debug:
	emcmake cmake -B build/wclap-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DMPLUG_BUILD_WCLAP=ON -DMPLUG_BUILD_EXAMPLES=ON -DMPLUG_BUILD_TESTS=OFF
	cmake --build build/wclap-debug

wclap-release:
	emcmake cmake -B build/wclap-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DMPLUG_BUILD_WCLAP=ON -DMPLUG_BUILD_EXAMPLES=ON -DMPLUG_BUILD_TESTS=OFF
	cmake --build build/wclap-release

# Test targets
.PHONY: test test-debug test-release test-asan test-tsan test-rtsan

test: test-debug

test-debug: debug
	ctest --preset debug

test-release: release
	ctest --preset release

test-asan: asan
	ctest --preset asan

test-tsan: tsan
	ctest --preset tsan

test-rtsan: rtsan
	ctest --preset rtsan

# Clean targets
.PHONY: clean clean-debug clean-release clean-sanitizers clean-web clean-wclap clean-all

clean: clean-debug

clean-debug:
	rm -rf build/debug

clean-release:
	rm -rf build/release build/relwithdebinfo build/minsize

clean-sanitizers:
	rm -rf build/asan build/tsan build/rtsan

clean-web:
	rm -rf build/web-debug build/web-release

clean-wclap:
	rm -rf build/wclap-debug build/wclap-release

clean-all:
	rm -rf build

# Help
.PHONY: help

help:
	@echo "MPlug Build Targets:"
	@echo ""
	@echo "  Native builds:"
	@echo "    make debug          - Debug build (default)"
	@echo "    make release        - Release build"
	@echo "    make relwithdebinfo - Release with debug info"
	@echo "    make minsize        - Minimum size release (with LTO)"
	@echo ""
	@echo "  Options:"
	@echo "    RUN=1               - Launch MPlug Gain after build"
	@echo "                          Example: make debug RUN=1"
	@echo ""
	@echo "  Sanitizer builds:"
	@echo "    make asan           - Address Sanitizer"
	@echo "    make tsan           - Thread Sanitizer"
	@echo "    make rtsan          - Real-Time Sanitizer"
	@echo ""
	@echo "  Web builds (requires Emscripten):"
	@echo "    make web-debug      - WebAssembly debug"
	@echo "    make web-release    - WebAssembly release"
	@echo ""
	@echo "  WCLAP builds (requires Emscripten):"
	@echo "    make wclap-debug    - WCLAP (WebAssembly CLAP) debug"
	@echo "    make wclap-release  - WCLAP (WebAssembly CLAP) release"
	@echo ""
	@echo "  Test targets:"
	@echo "    make test           - Run tests (debug)"
	@echo "    make test-release   - Run tests (release)"
	@echo "    make test-asan      - Run tests with ASan"
	@echo "    make test-tsan      - Run tests with TSan"
	@echo "    make test-rtsan     - Run tests with RTSan"
	@echo ""
	@echo "  Clean targets:"
	@echo "    make clean          - Clean debug build"
	@echo "    make clean-release  - Clean release builds"
	@echo "    make clean-sanitizers - Clean sanitizer builds"
	@echo "    make clean-web      - Clean web builds"
	@echo "    make clean-wclap    - Clean WCLAP builds"
	@echo "    make clean-all      - Clean everything"
