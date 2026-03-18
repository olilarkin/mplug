# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugMidiArpeggiator - Demonstrates MIDI-only plugin (no audio I/O)
  mplug_add_plugin(MPlugMidiArpeggiator
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    PLUGIN_ID "com.mplug.midi-arpeggiator"
    MAX_ENABLED OFF
    AU_SUBTYPE "marp"
    AU_TYPE "aumi"
    CLAP_DESCRIPTION "MIDI arpeggiator note effect"
    CLAP_FEATURES "note-effect"
    VST3_CATEGORY "Fx"
    APP_NAME "MPlug MIDI Arpeggiator"
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )
endif()

# MPlugMidiArpeggiator WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugMidiArpeggiatorWClap
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    PLUGIN_ID "com.mplug.midi-arpeggiator"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "MIDI arpeggiator note effect"
    FEATURES "note-effect"
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )

  # MPlugMidiArpeggiator MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugMidiArpeggiatorMcpApp
      WCLAP_TARGET MPlugMidiArpeggiatorWClap
      PLUGIN_CLASS MPlugMidiArpeggiator
      PLUGIN_HEADER src/midi_arpeggiator.h
      PLUGIN_ID "com.mplug.midi-arpeggiator"
      PLUGIN_NAME "MPlug MIDI Arpeggiator"
      DESCRIPTION "A MIDI arpeggiator that transforms held notes into rhythmic patterns. Supports various arpeggio modes and timing options."
      FEATURES "note-effect"
    )
  endif()
endif()
