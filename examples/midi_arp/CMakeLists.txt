# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugMidiArpeggiator - Demonstrates MIDI-only plugin (no audio I/O)
  mplug_add_plugin(MPlugMidiArpeggiator
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    PLUGIN_ID "com.mplug.midi-arpeggiator"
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
