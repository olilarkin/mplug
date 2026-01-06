# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugMultiChannelGain AudioUnit
  mplug_add_audiounit(MPlugMultiChannelGainAUv2
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    FACTORY_NAME MPlugMultiChannelGainAUFactory
    IDENTIFIER "com.mplug.multichannel-gain"
    MANUFACTURER "MPlg"
    SUBTYPE "mcgn"
    TYPE "aufx"
    VERSION "1.0.0"
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )

  # MPlugMultiChannelGain CLAP - demonstrates flexible channel configuration
  mplug_add_clap(MPlugMultiChannelGainClap
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    PLUGIN_ID "com.mplug.multichannel-gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "Gain plugin with flexible channel configuration"
    FEATURES "audio-effect" "utility"
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )

  # MPlugMultiChannelGain VST3 - demonstrates flexible channel configuration
  mplug_add_vst3(MPlugMultiChannelGainVST3
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    PLUGIN_ID "com.mplug.multichannel-gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Fx"
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )

  # MPlugMultiChannelGain Standalone App
  mplug_add_app(MPlugMultiChannelGainApp
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    APP_NAME "MPlug MultiChannel Gain"
    IDENTIFIER "com.mplug.multichannel-gain.app"
    VERSION "1.0.0"
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )

  # MPlugMultiChannelGain CLI (headless)
  mplug_add_cli(MPlugMultiChannelGainCli
    PLUGIN_CLASS MPlugMultiChannelGain
    PLUGIN_HEADER src/multichannel_gain.h
    SOURCES
      src/multichannel_gain.h
      src/multichannel_gain.cpp
  )
endif()
