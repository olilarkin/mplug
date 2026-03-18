# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugMultiChannelGain - Demonstrates flexible channel configuration
  mplug_add_plugin(MPlugMultiChannelGain
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    PLUGIN_ID "com.mplug.multichannel-gain"
    MAX_ENABLED OFF
    AU_SUBTYPE "mcgn"
    CLAP_DESCRIPTION "Gain plugin with flexible channel configuration"
    CLAP_FEATURES "audio-effect" "utility"
    VST3_CATEGORY "Fx"
    APP_NAME "MPlug MultiChannel Gain"
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )
endif()
