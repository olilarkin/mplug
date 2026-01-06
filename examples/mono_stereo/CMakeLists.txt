# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugMonoToStereo - Demonstrates N-M channel configuration
  mplug_add_plugin(MPlugMonoToStereo
    PLUGIN_CLASS MPlugMonoToStereo
    PLUGIN_HEADER src/mplug_mono_stereo.h
    PLUGIN_ID "com.mplug.mono-to-stereo"
    AU_SUBTYPE "m2st"
    CLAP_DESCRIPTION "Mono to stereo converter"
    CLAP_FEATURES "audio-effect" "utility" "mono" "stereo"
    VST3_CATEGORY "Fx|Tools"
    APP_NAME "MPlug Mono To Stereo"
    SOURCES
      src/mplug_mono_stereo.h
      src/mplug_mono_stereo.cpp
  )
endif()
