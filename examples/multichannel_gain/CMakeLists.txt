include(MPlugAudioUnit)
include(MPlugClap)

# MPlugMultiChannelGain AudioUnit
mplug_add_audiounit(MPlugMultiChannelGain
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
