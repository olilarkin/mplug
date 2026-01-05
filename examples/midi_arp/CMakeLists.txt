include(MPlugAudioUnit)

# MidiArpeggiator AudioUnit - demonstrates MIDI-only plugin (no audio I/O)
mplug_add_audiounit(MidiArpeggiator
  PLUGIN_CLASS MidiArpeggiator
  FACTORY_NAME MidiArpeggiatorAUFactory
  IDENTIFIER "com.mplug.midi-arpeggiator"
  MANUFACTURER "MPlg"
  SUBTYPE "marp"
  TYPE "aumi"
  VERSION "1.0.0"
  SOURCES
    src/midi_arpeggiator.h
    src/midi_arpeggiator.cpp
    src/midi_arpeggiator_au.mm
)
