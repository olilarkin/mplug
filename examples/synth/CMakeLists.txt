include(MPlugAudioUnit)

# MPlugSynth AudioUnit (Instrument)
mplug_add_audiounit(MPlugSynth
  PLUGIN_CLASS MPlugSynth
  FACTORY_NAME MPlugSynthAUFactory
  IDENTIFIER "com.mplug.synth"
  MANUFACTURER "MPlg"
  SUBTYPE "synt"
  TYPE "aumu"
  VERSION "1.0.0"
  SOURCES
    src/mplug_synth.h
    src/mplug_synth.cpp
    src/mplug_synth_au.mm
)
