include(MPlugAudioUnit)
include(MPlugClap)

# DrumMachine AudioUnit - demonstrates multi-bus output (main + aux)
mplug_add_audiounit(DrumMachine
  PLUGIN_CLASS DrumMachine
  PLUGIN_HEADER src/drum_machine.h
  FACTORY_NAME DrumMachineAUFactory
  IDENTIFIER "com.mplug.drum-machine"
  MANUFACTURER "MPlg"
  SUBTYPE "drmm"
  TYPE "aumu"
  VERSION "1.0.0"
  SOURCES
    src/drum_machine.h
    src/drum_machine.cpp
)

# DrumMachine CLAP - demonstrates multi-bus output (main + aux)
mplug_add_clap(DrumMachineClap
  PLUGIN_CLASS DrumMachine
  PLUGIN_HEADER src/drum_machine.h
  PLUGIN_ID "com.mplug.drum-machine"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "Drum machine instrument with multi-bus output"
  FEATURES "instrument" "drum-machine" "stereo"
  SOURCES
    src/drum_machine.h
    src/drum_machine.cpp
)
