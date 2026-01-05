include(MPlugAudioUnit)
include(MPlugClap)

# MPlugSynth AudioUnit (Instrument)
mplug_add_audiounit(MPlugSynth
  PLUGIN_CLASS MPlugSynth
  PLUGIN_HEADER src/mplug_synth.h
  FACTORY_NAME MPlugSynthAUFactory
  IDENTIFIER "com.mplug.synth"
  MANUFACTURER "MPlg"
  SUBTYPE "synt"
  TYPE "aumu"
  VERSION "1.0.0"
  SOURCES
    src/mplug_synth.h
    src/mplug_synth.cpp
)

# MPlugSynth CLAP (Instrument)
mplug_add_clap(MPlugSynthClap
  PLUGIN_CLASS MPlugSynth
  PLUGIN_HEADER src/mplug_synth.h
  PLUGIN_ID "com.mplug.synth"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "A simple synthesizer instrument"
  FEATURES "instrument" "synthesizer"
  SOURCES
    src/mplug_synth.h
    src/mplug_synth.cpp
)
