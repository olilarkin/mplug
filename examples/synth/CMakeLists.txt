# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugSynth - Simple synthesizer instrument
  mplug_add_plugin(MPlugSynth
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    PLUGIN_ID "com.mplug.synth"
    AU_SUBTYPE "synt"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "A simple synthesizer instrument"
    CLAP_FEATURES "instrument" "synthesizer"
    VST3_CATEGORY "Instrument|Synth"
    APP_NAME "MPlug Synth"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )
endif()

# MPlugSynth WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugSynthWClap
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    PLUGIN_ID "com.mplug.synth"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A simple synthesizer instrument"
    FEATURES "instrument" "synthesizer"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )

  # MPlugSynth MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugSynthMcpApp
      WCLAP_TARGET MPlugSynthWClap
      PLUGIN_CLASS MPlugSynth
      PLUGIN_HEADER src/mplug_synth.h
      PLUGIN_ID "com.mplug.synth"
      PLUGIN_NAME "MPlug Synth"
      DESCRIPTION "A polyphonic subtractive synthesizer with ADSR envelope and resonant lowpass filter. Play notes using the virtual keyboard."
      FEATURES "instrument" "synthesizer"
    )
  endif()
endif()
