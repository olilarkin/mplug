# Faust Effect Example
# Demonstrates Faust DSP integration in MPlug

# This example requires Faust support to be enabled
if(NOT MPLUG_ENABLE_FAUST)
  message(STATUS "Skipping faust_effect example (MPLUG_ENABLE_FAUST is OFF)")
  return()
endif()

include(MPlugFaust)

# Native plugin builds (skip when building with Emscripten)
if(NOT EMSCRIPTEN)
  # Check if Faust is actually available (development mode requires libfaust)
  if(NOT FAUST_LIBRARY OR NOT FAUST_INCLUDE_DIR)
    message(STATUS "Skipping faust_effect native build (libfaust not found)")
    message(STATUS "  To build this example, install Faust or set FAUST_LIBRARY and FAUST_INCLUDE_DIR")
  else()
    mplug_add_faust_plugin(FaustEffect
      DSP_FILE src/faust_effect.dsp
      PLUGIN_ID "com.mplug.fausteffect"
      AU_SUBTYPE "fxEf"
      AUV3_SUBTYPE "fxE3"
      MODE DEVELOPMENT
      MAX_PARAMETERS 32
      CLAP_DESCRIPTION "A simple Faust effect demonstrating Faust integration"
      CLAP_FEATURES "audio-effect" "filter" "distortion"
      VST3_CATEGORY "Fx|Filter"
      APP_NAME "MPlug Faust Effect"
      VENDOR "MPlug"
      VERSION "1.0.0"
    )
  endif()
endif()

# WCLAP build (requires Emscripten and MPLUG_BUILD_WCLAP)
if(MPLUG_BUILD_WCLAP)
  mplug_add_faust_wclap(FaustEffectWClap
    DSP_FILE src/faust_effect.dsp
    PLUGIN_ID "com.mplug.fausteffect"
    PLUGIN_NAME "Faust Effect"
    DESCRIPTION "A Faust effect demonstrating filter and distortion"
    FEATURES "audio-effect" "filter" "distortion"
    MAX_PARAMETERS 32
    VENDOR "MPlug"
    VERSION "1.0.0"
  )

  # MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(FaustEffectMcpApp
      WCLAP_TARGET FaustEffectWClap
      PLUGIN_CLASS FaustEffect
      PLUGIN_HEADER "${CMAKE_CURRENT_BINARY_DIR}/FaustEffectWClap_faust.h"
      PLUGIN_ID "com.mplug.fausteffect"
      PLUGIN_NAME "MPlug Faust Effect"
      DESCRIPTION "A Faust-based audio effect with filter and distortion processing."
      FEATURES "audio-effect" "filter" "distortion"
      INCLUDE_DIRS "${FAUST_INCLUDE_DIR}"
      COMPILE_DEFINITIONS "FAUST_CLASS_NAME=FaustEffect" "FAUST_MAX_PARAMETERS=32"
    )
  endif()
endif()
