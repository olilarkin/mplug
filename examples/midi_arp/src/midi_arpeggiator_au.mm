#include "midi_arpeggiator.h"
#include "mplug_audiounit_factory.h"

// Register MidiArpeggiator as an AudioUnit (MIDI effect)
MPLUG_AUDIOUNIT(MidiArpeggiator, MidiArpeggiatorAUFactory)
