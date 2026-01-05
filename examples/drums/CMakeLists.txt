include(MPlugAudioUnit)
include(MPlugClap)

# MPlugDrumMachine AudioUnit - demonstrates multi-bus output (main + aux)
mplug_add_audiounit(MPlugDrumMachine
  PLUGIN_CLASS MPlugDrumMachine
  PLUGIN_HEADER src/drum_machine.h
  FACTORY_NAME MPlugDrumMachineAUFactory
  IDENTIFIER "com.mplug.drum-machine"
  MANUFACTURER "MPlg"
  SUBTYPE "drmm"
  TYPE "aumu"
  VERSION "1.0.0"
  SOURCES
    src/drum_machine.h
    src/drum_machine.cpp
)

# MPlugDrumMachine CLAP - demonstrates multi-bus output (main + aux)
mplug_add_clap(MPlugDrumMachineClap
  PLUGIN_CLASS MPlugDrumMachine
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
