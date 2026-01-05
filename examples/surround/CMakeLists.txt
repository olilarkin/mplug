include(MPlugAudioUnit)
include(MPlugClap)

# SurroundReverb AudioUnit - demonstrates 5.1 surround (6-channel) I/O
mplug_add_audiounit(SurroundReverb
  PLUGIN_CLASS SurroundReverb
  PLUGIN_HEADER src/surround_reverb.h
  FACTORY_NAME SurroundReverbAUFactory
  IDENTIFIER "com.mplug.surround-reverb"
  MANUFACTURER "MPlg"
  SUBTYPE "srev"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/surround_reverb.h
    src/surround_reverb.cpp
)

# SurroundReverb CLAP - demonstrates 5.1 surround (6-channel) I/O
mplug_add_clap(SurroundReverbClap
  PLUGIN_CLASS SurroundReverb
  PLUGIN_HEADER src/surround_reverb.h
  PLUGIN_ID "com.mplug.surround-reverb"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "5.1 surround reverb effect"
  FEATURES "audio-effect" "reverb" "surround"
  SOURCES
    src/surround_reverb.h
    src/surround_reverb.cpp
)
