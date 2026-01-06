# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugSurroundReverb - Demonstrates 5.1 surround (6-channel) I/O
  mplug_add_plugin(MPlugSurroundReverb
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    PLUGIN_ID "com.mplug.surround-reverb"
    AU_SUBTYPE "srev"
    CLAP_DESCRIPTION "5.1 surround reverb effect"
    CLAP_FEATURES "audio-effect" "reverb" "surround"
    VST3_CATEGORY "Fx|Reverb"
    APP_NAME "MPlug Surround Reverb"
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )
endif()
