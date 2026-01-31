# MPlug Makefile - Convenience wrapper for CMake presets

# Load .env file if it exists (for TEAM_ID etc)
-include .env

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
.PHONY: asan tsan rtsan rtsan-standalone

asan:
	$(CMAKE_CMD) --preset asan
	$(CMAKE_CMD) --build --preset asan

tsan:
	$(CMAKE_CMD) --preset tsan
	$(CMAKE_CMD) --build --preset tsan

rtsan:
	$(CMAKE_CMD) --preset rtsan
	$(CMAKE_CMD) --build --preset rtsan

rtsan-standalone:
	$(CMAKE_CMD) --preset rtsan-standalone
	$(CMAKE_CMD) --build --preset rtsan-standalone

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

# MCP App builds (requires Emscripten)
.PHONY: mcpapp mcpapp-debug mcpapp-release

mcpapp: mcpapp-release

mcpapp-debug:
	emcmake cmake -B build/mcpapp-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug \
		-DMPLUG_BUILD_WCLAP=ON -DMPLUG_BUILD_MCP_APP=ON \
		-DMPLUG_BUILD_EXAMPLES=ON -DMPLUG_BUILD_TESTS=OFF
	cmake --build build/mcpapp-debug

mcpapp-release:
	emcmake cmake -B build/mcpapp-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
		-DMPLUG_BUILD_WCLAP=ON -DMPLUG_BUILD_MCP_APP=ON \
		-DMPLUG_BUILD_EXAMPLES=ON -DMPLUG_BUILD_TESTS=OFF
	cmake --build build/mcpapp-release

# AUv3 builds (requires Xcode generator, macOS only)
.PHONY: auv3 auv3-ios auv3-deploy auv3-configure

AUV3_SCHEMES = MPlugGainAUv3App MPlugSynthAUv3App MPlugMonoToStereoAUv3App \
               MPlugSidechainCompressorAUv3App MPlugSurroundReverbAUv3App \
               MPlugDrumMachineAUv3App MPlugMidiArpeggiatorAUv3App MPlugMultiChannelGainAUv3App

auv3-configure:
	cmake -G Xcode -B build-xcode -DMPLUG_BUILD_AUV3=ON $(if $(TEAM_ID),-DMPLUG_AUV3_TEAM_ID=$(TEAM_ID),)

auv3: auv3-configure
	@if [ -z "$(TEAM_ID)" ]; then echo "Error: TEAM_ID required for AUv3 builds. Use: make auv3 TEAM_ID=YOUR_TEAM_ID"; exit 1; fi
	@for scheme in $(AUV3_SCHEMES); do \
		echo "=== Building $$scheme for macOS ==="; \
		xcodebuild -project build-xcode/mplug.xcodeproj -scheme $$scheme \
			-destination 'generic/platform=macOS' -configuration Debug build || exit 1; \
	done

auv3-ios: auv3-configure
	@if [ -z "$(TEAM_ID)" ]; then echo "Error: TEAM_ID required for AUv3 builds. Use: make auv3-ios TEAM_ID=YOUR_TEAM_ID"; exit 1; fi
	@for scheme in $(AUV3_SCHEMES); do \
		echo "=== Building $$scheme for iOS ==="; \
		xcodebuild -project build-xcode/mplug.xcodeproj -scheme $$scheme \
			-destination 'generic/platform=iOS' -configuration Debug build || exit 1; \
	done

# Deploy to iOS device (requires ios-deploy: brew install ios-deploy)
# Usage: make auv3-deploy APP=MPlugGain
auv3-deploy: auv3-configure
	@if [ -z "$(TEAM_ID)" ]; then echo "Error: TEAM_ID required. Set in .env or use: make auv3-deploy APP=MPlugGain TEAM_ID=XXX"; exit 1; fi
	@if [ -z "$(APP)" ]; then echo "Error: APP required. Use: make auv3-deploy APP=MPlugGain"; exit 1; fi
	@if ! command -v ios-deploy >/dev/null 2>&1; then echo "Error: ios-deploy not found. Install with: brew install ios-deploy"; exit 1; fi
	@echo "=== Building $(APP)AUv3App for iOS ==="
	@xcodebuild -project build-xcode/mplug.xcodeproj -scheme $(APP)AUv3App \
		-destination 'generic/platform=iOS' -configuration Debug build || exit 1
	@echo "=== Deploying $(APP) AUv3.app to device ==="
	@ios-deploy --bundle "build-xcode/out/Debug-iphoneos/$(APP) AUv3.app" --debug

# Test targets
.PHONY: test test-debug test-release test-asan test-tsan test-rtsan test-rtsan-standalone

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

test-rtsan-standalone: rtsan-standalone
	ctest --preset rtsan-standalone

# Clean targets
.PHONY: clean clean-debug clean-release clean-sanitizers clean-web clean-wclap clean-mcpapp clean-auv3 clean-all

clean: clean-debug

clean-debug:
	rm -rf build/debug

clean-release:
	rm -rf build/release build/relwithdebinfo build/minsize

clean-sanitizers:
	rm -rf build/asan build/tsan build/rtsan build/rtsan-standalone

clean-web:
	rm -rf build/web-debug build/web-release

clean-wclap:
	rm -rf build/wclap-debug build/wclap-release

clean-mcpapp:
	rm -rf build/mcpapp-debug build/mcpapp-release

clean-auv3:
	rm -rf build-xcode

clean-all:
	rm -rf build build-xcode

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
	@echo "    make asan             - Address Sanitizer"
	@echo "    make tsan             - Thread Sanitizer"
	@echo "    make rtsan            - Real-Time Sanitizer (compiler)"
	@echo "    make rtsan-standalone - Real-Time Sanitizer (standalone library)"
	@echo ""
	@echo "  Web builds (requires Emscripten):"
	@echo "    make web-debug      - WebAssembly debug"
	@echo "    make web-release    - WebAssembly release"
	@echo ""
	@echo "  WCLAP builds (requires Emscripten):"
	@echo "    make wclap-debug    - WCLAP (WebAssembly CLAP) debug"
	@echo "    make wclap-release  - WCLAP (WebAssembly CLAP) release"
	@echo ""
	@echo "  MCP App builds (requires Emscripten):"
	@echo "    make mcpapp         - MCP App release (default)"
	@echo "    make mcpapp-debug   - MCP App debug"
	@echo "    make mcpapp-release - MCP App release"
	@echo ""
	@echo "  AUv3 builds (macOS only, requires Xcode):"
	@echo "    make auv3              - Build all AUv3 examples for macOS"
	@echo "    make auv3-ios          - Build all AUv3 examples for iOS"
	@echo "    make auv3-deploy APP=X - Build and deploy to iOS device"
	@echo "    TEAM_ID=XXX            - Set via .env file or command line"
	@echo ""
	@echo "  Test targets:"
	@echo "    make test           - Run tests (debug)"
	@echo "    make test-release   - Run tests (release)"
	@echo "    make test-asan      - Run tests with ASan"
	@echo "    make test-tsan      - Run tests with TSan"
	@echo "    make test-rtsan     - Run tests with RTSan"
	@echo "    make test-rtsan-standalone - Run tests with RTSan (standalone)"
	@echo ""
	@echo "  Clean targets:"
	@echo "    make clean          - Clean debug build"
	@echo "    make clean-release  - Clean release builds"
	@echo "    make clean-sanitizers - Clean sanitizer builds"
	@echo "    make clean-web      - Clean web builds"
	@echo "    make clean-wclap    - Clean WCLAP builds"
	@echo "    make clean-mcpapp   - Clean MCP App builds"
	@echo "    make clean-auv3     - Clean AUv3 builds"
	@echo "    make clean-all      - Clean everything"
