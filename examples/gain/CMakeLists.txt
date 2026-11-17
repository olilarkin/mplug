# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # Platform-specific editor sources and frameworks. The AppKit editor is
  # macOS-only; iOS, visionOS and Linux build the plugin without an editor.
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(MPLUG_GAIN_EDITOR_SOURCES src/mplug_gain_editor_mac.mm)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
    set(MPLUG_GAIN_EDITOR_LIBS ${APPKIT_FRAMEWORK} ${COCOA_FRAMEWORK})
  elseif(WIN32)
    set(MPLUG_GAIN_EDITOR_SOURCES src/mplug_gain_editor_win.cpp)
    set(MPLUG_GAIN_EDITOR_LIBS)
  else()
    set(MPLUG_GAIN_EDITOR_SOURCES)
    set(MPLUG_GAIN_EDITOR_LIBS)
  endif()

  mplug_add_plugin(MPlugGain
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    PLUGIN_ID "com.mplug.gain"
    AU_SUBTYPE "gain"
    CLAP_DESCRIPTION "A simple stereo gain plugin"
    CLAP_FEATURES "audio-effect" "utility" "stereo"
    AAX_MANUFACTURER_ID "MPlg"
    AAX_PRODUCT_ID "MPGn"
    AAX_TYPE_ID "gain"
    AAX_CATEGORY "AAX_ePlugInCategory_None"
    APP_NAME "MPlug Gain"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
    EDITOR_SOURCES
      ${MPLUG_GAIN_EDITOR_SOURCES}
    LINK_LIBRARIES
      ${MPLUG_GAIN_EDITOR_LIBS}
  )
endif()

# MPlugGain WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugGainWClap
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    PLUGIN_ID "com.mplug.gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A simple stereo gain plugin"
    FEATURES "audio-effect" "utility" "stereo"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
  )

  # MPlugGain MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugGainMcpApp
      WCLAP_TARGET MPlugGainWClap
      PLUGIN_CLASS MPlugGain
      PLUGIN_HEADER src/mplug_gain.h
      PLUGIN_ID "com.mplug.gain"
      PLUGIN_NAME "MPlug Gain"
      DESCRIPTION "A simple stereo gain plugin for audio processing. Allows adjusting the volume level of audio signals."
      FEATURES "audio-effect" "utility" "stereo"
    )
  endif()
endif()
