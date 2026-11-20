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

  # Apply struct padding fix for params_get_info (handles WASM32/native64 layout mismatch)
  # Read the patched version and overwrite the original
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/patches/wclap-plugin-patched.h" PATCHED_CONTENT)
  file(WRITE "${wclap-bridge_SOURCE_DIR}/source/_generic/wclap-plugin.h" "${PATCHED_CONTENT}")

  add_subdirectory(${wclap-bridge_SOURCE_DIR} ${wclap-bridge_BINARY_DIR})
endif()

# Include format helpers
include(MPlugApp)
include(MPlugAudioUnit)
include(MPlugClap)
include(MPlugVST3)
include(MPlugCli)

# Common sources
set(WCLAP_HOST_SOURCES
  src/wclap_host.h
  src/wclap_host.cpp
)

# Platform-specific editor sources and frameworks
if(APPLE)
  set(WCLAP_HOST_EDITOR_SOURCES src/wclap_host_editor_mac.mm)
  find_library(WEBKIT_FRAMEWORK WebKit REQUIRED)
  find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
  set(WCLAP_HOST_LIBS wclap-bridge ${WEBKIT_FRAMEWORK} ${COCOA_FRAMEWORK})
elseif(WIN32)
  set(WCLAP_HOST_EDITOR_SOURCES src/wclap_host_editor_win.cpp)
  set(WCLAP_HOST_LIBS wclap-bridge ole32)
else()
  set(WCLAP_HOST_EDITOR_SOURCES)
  set(WCLAP_HOST_LIBS wclap-bridge)
endif()

# Helper function to configure WCLAP host targets
function(configure_wclap_host_target TARGET_NAME)
  target_link_libraries(${TARGET_NAME} PRIVATE ${WCLAP_HOST_LIBS})
  target_include_directories(${TARGET_NAME} PRIVATE ${wclap-bridge_SOURCE_DIR}/include)
endfunction()

# AudioUnit v2
if(APPLE)
  mplug_add_audiounit(MPlugWClapHostAUv2
    PLUGIN_CLASS MPlugWClapHost
    PLUGIN_HEADER src/wclap_host.h
    FACTORY_NAME MPlugWClapHostAUFactory
    IDENTIFIER "com.mplug.wclap-host"
    MANUFACTURER "MPlg"
    SUBTYPE "wchst"
    TYPE "aufx"
    VERSION "1.0.0"
    SOURCES
      ${WCLAP_HOST_SOURCES}
      ${WCLAP_HOST_EDITOR_SOURCES}
  )
  configure_wclap_host_target(MPlugWClapHostAUv2)
endif()

# CLAP
mplug_add_clap(MPlugWClapHostClap
  PLUGIN_CLASS MPlugWClapHost
  PLUGIN_HEADER src/wclap_host.h
  PLUGIN_ID "com.mplug.wclap-host"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "WCLAP host - loads WebAssembly CLAP plugins"
  FEATURES "audio-effect" "utility"
  SOURCES
    ${WCLAP_HOST_SOURCES}
    ${WCLAP_HOST_EDITOR_SOURCES}
)
configure_wclap_host_target(MPlugWClapHostClap)

# VST3
mplug_add_vst3(MPlugWClapHostVST3
  PLUGIN_CLASS MPlugWClapHost
  PLUGIN_HEADER src/wclap_host.h
  PLUGIN_ID "com.mplug.wclap-host"
  VENDOR "MPlug"
  VERSION "1.0.0"
  CATEGORY "Fx"
  SOURCES
    ${WCLAP_HOST_SOURCES}
    ${WCLAP_HOST_EDITOR_SOURCES}
)
configure_wclap_host_target(MPlugWClapHostVST3)

# Standalone App
mplug_add_app(MPlugWClapHostApp
  PLUGIN_CLASS MPlugWClapHost
  PLUGIN_HEADER src/wclap_host.h
  APP_NAME "WCLAP Host"
  IDENTIFIER "com.mplug.wclap-host.app"
  VERSION "1.0.0"
  SOURCES
    ${WCLAP_HOST_SOURCES}
    ${WCLAP_HOST_EDITOR_SOURCES}
)
if(TARGET MPlugWClapHostApp)
  configure_wclap_host_target(MPlugWClapHostApp)
endif()

# CLI (headless, no editor)
mplug_add_cli(MPlugWClapHostCli
  PLUGIN_CLASS MPlugWClapHost
  PLUGIN_HEADER src/wclap_host.h
  SOURCES
    ${WCLAP_HOST_SOURCES}
)
configure_wclap_host_target(MPlugWClapHostCli)
