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
