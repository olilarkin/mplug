include(MPlugAudioUnit)

# DrumMachine AudioUnit - demonstrates multi-bus output (main + aux)
mplug_add_audiounit(DrumMachine
  PLUGIN_CLASS DrumMachine
  FACTORY_NAME DrumMachineAUFactory
  IDENTIFIER "com.mplug.drum-machine"
  MANUFACTURER "MPlg"
  SUBTYPE "drmm"
  TYPE "aumu"
  VERSION "1.0.0"
  SOURCES
    src/drum_machine.h
    src/drum_machine.cpp
    src/drum_machine_au.mm
)
