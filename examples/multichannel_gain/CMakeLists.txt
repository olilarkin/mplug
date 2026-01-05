include(MPlugAudioUnit)

# MultiChannelGain AudioUnit
mplug_add_audiounit(MultiChannelGain
  PLUGIN_CLASS MultiChannelGain
  FACTORY_NAME MultiChannelGainAUFactory
  IDENTIFIER "com.mplug.multichannel-gain"
  MANUFACTURER "MPlg"
  SUBTYPE "mcgn"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/multichannel_gain.h
    src/multichannel_gain.cpp
    src/multichannel_gain_au.mm
)
