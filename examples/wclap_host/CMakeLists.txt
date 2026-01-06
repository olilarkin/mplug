# WCLAP Host Example
# Loads and hosts WCLAP (WebAssembly CLAP) plugins via wclap-bridge
# Requires MPLUG_BUILD_WCLAP_HOST=ON (heavy dependency: Wasmtime ~50MB)

include(FetchContent)

# Fetch wclap-bridge from GitHub
FetchContent_Declare(
  wclap-bridge
  GIT_REPOSITORY https://github.com/WebCLAP/wclap-bridge.git
  GIT_TAG main
  GIT_SHALLOW TRUE
)

# Populate but don't configure yet - we need to handle the choc conflict
FetchContent_GetProperties(wclap-bridge)
if(NOT wclap-bridge_POPULATED)
  FetchContent_Populate(wclap-bridge)

  # Patch wclap-bridge's CMakeLists.txt to skip choc if target already exists
  file(READ "${wclap-bridge_SOURCE_DIR}/CMakeLists.txt" WCLAP_BRIDGE_CMAKE)
  string(REPLACE
    "add_subdirectory(\${CMAKE_CURRENT_LIST_DIR}/modules/choc)"
    "if(NOT TARGET choc)\n  add_subdirectory(\${CMAKE_CURRENT_LIST_DIR}/modules/choc)\nendif()"
    WCLAP_BRIDGE_CMAKE "${WCLAP_BRIDGE_CMAKE}")
  file(WRITE "${wclap-bridge_SOURCE_DIR}/CMakeLists.txt" "${WCLAP_BRIDGE_CMAKE}")

  add_subdirectory(${wclap-bridge_SOURCE_DIR} ${wclap-bridge_BINARY_DIR})
endif()

# Build as CLAP plugin
include(MPlugClap)

mplug_add_clap(MPlugWClapHost
  PLUGIN_CLASS MPlugWClapHost
  PLUGIN_HEADER src/wclap_host.h
  PLUGIN_ID "com.mplug.wclap-host"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "WCLAP host - loads WebAssembly CLAP plugins"
  FEATURES "audio-effect" "utility"
  SOURCES
    src/wclap_host.h
    src/wclap_host.cpp
    $<$<PLATFORM_ID:Darwin>:src/wclap_host_editor_mac.mm>
)

target_link_libraries(MPlugWClapHost PRIVATE wclap-bridge)
target_include_directories(MPlugWClapHost PRIVATE ${wclap-bridge_SOURCE_DIR}/include)

# WebView editor requires WebKit on macOS
if(APPLE)
  find_library(WEBKIT_FRAMEWORK WebKit REQUIRED)
  find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
  target_link_libraries(MPlugWClapHost PRIVATE ${WEBKIT_FRAMEWORK} ${COCOA_FRAMEWORK})
endif()
