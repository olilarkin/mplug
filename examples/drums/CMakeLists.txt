# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugDrumMachine - Demonstrates multi-bus output (main + aux)
  mplug_add_plugin(MPlugDrumMachine
    PLUGIN_CLASS MPlugDrumMachine
    PLUGIN_HEADER src/drum_machine.h
    PLUGIN_ID "com.mplug.drum-machine"
    AU_SUBTYPE "drmm"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "Drum machine instrument with multi-bus output"
    CLAP_FEATURES "instrument" "drum-machine" "stereo"
    VST3_CATEGORY "Instrument|Drum"
    APP_NAME "MPlug Drum Machine"
    SOURCES
      src/drum_machine.h
      src/drum_machine.cpp
  )
endif()

# MPlugDrumMachine WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugDrumMachineWClap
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

  # MPlugDrumMachine MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugDrumMachineMcpApp
      TRIGGER_MODE
      WCLAP_TARGET MPlugDrumMachineWClap
      PLUGIN_CLASS MPlugDrumMachine
      PLUGIN_HEADER src/drum_machine.h
      PLUGIN_ID "com.mplug.drum-machine"
      PLUGIN_NAME "MPlug Drum Machine"
      DESCRIPTION "A drum machine instrument with synthesized percussion sounds. Trigger drum hits using the pads."
      FEATURES "instrument" "drum-machine" "stereo"
      TRIGGER_PADS
        "Kick:36:#e74c3c"
        "Snare:38:#3498db"
        "HiHat:42:#f39c12"
        "Tom:48:#9b59b6"
    )
  endif()
endif()
