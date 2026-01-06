# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugDrumMachine AudioUnit - demonstrates multi-bus output (main + aux)
  mplug_add_audiounit(MPlugDrumMachineAUv2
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

  # MPlugDrumMachine VST3 - demonstrates multi-bus output (main + aux)
  mplug_add_vst3(MPlugDrumMachineVST3
    PLUGIN_CLASS MPlugDrumMachine
    PLUGIN_HEADER src/drum_machine.h
    PLUGIN_ID "com.mplug.drum-machine"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Instrument|Drum"
    SOURCES
      src/drum_machine.h
      src/drum_machine.cpp
  )

  # MPlugDrumMachine Standalone App
  mplug_add_app(MPlugDrumMachineApp
    PLUGIN_CLASS MPlugDrumMachine
    PLUGIN_HEADER src/drum_machine.h
    APP_NAME "MPlug Drum Machine"
    IDENTIFIER "com.mplug.drum-machine.app"
    VERSION "1.0.0"
    SOURCES
      src/drum_machine.h
      src/drum_machine.cpp
  )

  # MPlugDrumMachine CLI (headless)
  mplug_add_cli(MPlugDrumMachineCli
    PLUGIN_CLASS MPlugDrumMachine
    PLUGIN_HEADER src/drum_machine.h
    SOURCES
      src/drum_machine.h
      src/drum_machine.cpp
  )
endif()
