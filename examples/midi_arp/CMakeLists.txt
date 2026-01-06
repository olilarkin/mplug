# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugMidiArpeggiator AudioUnit - demonstrates MIDI-only plugin (no audio I/O)
  mplug_add_audiounit(MPlugMidiArpeggiatorAUv2
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    FACTORY_NAME MPlugMidiArpeggiatorAUFactory
    IDENTIFIER "com.mplug.midi-arpeggiator"
    MANUFACTURER "MPlg"
    SUBTYPE "marp"
    TYPE "aumi"
    VERSION "1.0.0"
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )

  # MPlugMidiArpeggiator CLAP - demonstrates MIDI-only plugin (no audio I/O)
  mplug_add_clap(MPlugMidiArpeggiatorClap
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

  # MPlugMidiArpeggiator VST3 - demonstrates MIDI-only plugin (no audio I/O)
  mplug_add_vst3(MPlugMidiArpeggiatorVST3
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    PLUGIN_ID "com.mplug.midi-arpeggiator"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Fx"
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )

  # MPlugMidiArpeggiator Standalone App
  mplug_add_app(MPlugMidiArpeggiatorApp
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    APP_NAME "MPlug MIDI Arpeggiator"
    IDENTIFIER "com.mplug.midi-arpeggiator.app"
    VERSION "1.0.0"
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )

  # MPlugMidiArpeggiator CLI (headless)
  mplug_add_cli(MPlugMidiArpeggiatorCli
    PLUGIN_CLASS MPlugMidiArpeggiator
    PLUGIN_HEADER src/midi_arpeggiator.h
    SOURCES
      src/midi_arpeggiator.h
      src/midi_arpeggiator.cpp
  )
endif()
