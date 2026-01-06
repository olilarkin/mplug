# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugDrumMachine - Demonstrates multi-bus output (main + aux)
  mplug_add_plugin(MPlugDrumMachine
    PLUGIN_CLASS MPlugDrumMachine
    PLUGIN_HEADER src/drum_machine.h
    PLUGIN_ID "com.mplug.drum-machine"
    AU_SUBTYPE "drmm"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "Drum machine instrument with multi-bus output"
    CLAP_FEATURES "instrument" "drum-machine" "stereo"
    VST3_CATEGORY "Instrument|Drum"
    APP_NAME "MPlug Drum Machine"
    SOURCES
      src/drum_machine.h
      src/drum_machine.cpp
  )
endif()
