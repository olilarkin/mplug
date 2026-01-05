include(MPlugAudioUnit)

# SurroundReverb AudioUnit - demonstrates 5.1 surround (6-channel) I/O
mplug_add_audiounit(SurroundReverb
  PLUGIN_CLASS SurroundReverb
  FACTORY_NAME SurroundReverbAUFactory
  IDENTIFIER "com.mplug.surround-reverb"
  MANUFACTURER "MPlg"
  SUBTYPE "srev"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/surround_reverb.h
    src/surround_reverb.cpp
    src/surround_reverb_au.mm
)
