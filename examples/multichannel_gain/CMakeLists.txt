include(MPlugAudioUnit)
include(MPlugClap)

# MultiChannelGain AudioUnit
mplug_add_audiounit(MultiChannelGain
  PLUGIN_CLASS MultiChannelGain
  PLUGIN_HEADER src/multichannel_gain.h
  FACTORY_NAME MultiChannelGainAUFactory
  IDENTIFIER "com.mplug.multichannel-gain"
  MANUFACTURER "MPlg"
  SUBTYPE "mcgn"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/multichannel_gain.h
    src/multichannel_gain.cpp
)

# MultiChannelGain CLAP - demonstrates flexible channel configuration
mplug_add_clap(MultiChannelGainClap
  PLUGIN_CLASS MultiChannelGain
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
