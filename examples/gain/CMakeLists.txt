include(MPlugAudioUnit)

# MPlugGain AudioUnit
mplug_add_audiounit(MPlugGain
  PLUGIN_CLASS MPlugGain
  FACTORY_NAME MPlugGainAUFactory
  IDENTIFIER "com.mplug.gain"
  MANUFACTURER "MPlg"
  SUBTYPE "gain"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/mplug_gain.h
    src/mplug_gain.cpp
    src/mplug_gain_au.mm
)
