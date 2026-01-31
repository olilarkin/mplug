# Faust Synth Example
# Demonstrates Faust-based instrument (synthesizer) in MPlug

# This example requires Faust support to be enabled
if(NOT MPLUG_ENABLE_FAUST)
  message(STATUS "Skipping faust_synth example (MPLUG_ENABLE_FAUST is OFF)")
  return()
endif()

include(MPlugFaust)

# Native plugin builds (skip when building with Emscripten)
if(NOT EMSCRIPTEN)
  # Check if Faust is actually available (development mode requires libfaust)
  if(NOT FAUST_LIBRARY OR NOT FAUST_INCLUDE_DIR)
    message(STATUS "Skipping faust_synth native build (libfaust not found)")
    message(STATUS "  To build this example, install Faust or set FAUST_LIBRARY and FAUST_INCLUDE_DIR")
  else()
    mplug_add_faust_plugin(FaustSynth
      DSP_FILE src/faust_synth.dsp
      PLUGIN_ID "com.mplug.faustsynth"
      AU_SUBTYPE "fsyn"
      AUV3_SUBTYPE "fsn3"
      AU_TYPE "aumu"
      MODE DEVELOPMENT
      MAX_PARAMETERS 32
      INPUT_CHANNELS 0
      OUTPUT_CHANNELS 2
      CLAP_DESCRIPTION "A simple Faust subtractive synthesizer"
      CLAP_FEATURES "instrument" "synthesizer"
      VST3_CATEGORY "Instrument|Synth"
      APP_NAME "MPlug Faust Synth"
      VENDOR "MPlug"
      VERSION "1.0.0"
    )
  endif()
endif()

# WCLAP build (requires Emscripten and MPLUG_BUILD_WCLAP)
if(MPLUG_BUILD_WCLAP)
  mplug_add_faust_wclap(FaustSynthWClap
    DSP_FILE src/faust_synth.dsp
    PLUGIN_ID "com.mplug.faustsynth"
    PLUGIN_NAME "Faust Synth"
    DESCRIPTION "A polyphonic subtractive synthesizer built with Faust"
    FEATURES "instrument" "synthesizer"
    MAX_PARAMETERS 32
    VENDOR "MPlug"
    VERSION "1.0.0"
  )

  # MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(FaustSynthMcpApp
      WCLAP_TARGET FaustSynthWClap
      PLUGIN_CLASS FaustSynth
      PLUGIN_HEADER "${CMAKE_CURRENT_BINARY_DIR}/FaustSynthWClap_faust.h"
      PLUGIN_ID "com.mplug.faustsynth"
      PLUGIN_NAME "MPlug Faust Synth"
      DESCRIPTION "A polyphonic physical modeling synthesizer using Karplus-Strong plucked string synthesis. Play notes using the virtual keyboard."
      FEATURES "instrument" "synthesizer"
      INCLUDE_DIRS "${FAUST_INCLUDE_DIR}"
      COMPILE_DEFINITIONS "FAUST_CLASS_NAME=FaustSynth" "FAUST_MAX_PARAMETERS=32"
    )
  endif()
endif()
