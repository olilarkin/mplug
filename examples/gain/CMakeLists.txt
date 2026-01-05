include(MPlugAudioUnit)
include(MPlugClap)
include(MPlugVST3)

# MPlugGain AudioUnit
mplug_add_audiounit(MPlugGainAUv2
  PLUGIN_CLASS MPlugGain
  PLUGIN_HEADER src/mplug_gain.h
  FACTORY_NAME MPlugGainAUFactory
  IDENTIFIER "com.mplug.gain"
  MANUFACTURER "MPlg"
  SUBTYPE "gain"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/mplug_gain.h
    src/mplug_gain.cpp
)

# MPlugGain CLAP
mplug_add_clap(MPlugGainClap
  PLUGIN_CLASS MPlugGain
  PLUGIN_HEADER src/mplug_gain.h
  PLUGIN_ID "com.mplug.gain"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "A simple stereo gain plugin"
  FEATURES "audio-effect" "utility" "stereo"
  SOURCES
    src/mplug_gain.h
    src/mplug_gain.cpp
)

# MPlugGain VST3
mplug_add_vst3(MPlugGainVST3
  PLUGIN_CLASS MPlugGain
  PLUGIN_HEADER src/mplug_gain.h
  PLUGIN_ID "com.mplug.gain"
  VENDOR "MPlug"
  VERSION "1.0.0"
  CATEGORY "Fx"
  SOURCES
    src/mplug_gain.h
    src/mplug_gain.cpp
)
