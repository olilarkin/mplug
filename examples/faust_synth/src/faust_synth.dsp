// MPlug Faust Synthesizer Example
// A simple polyphonic subtractive synthesizer demonstrating Faust instrument integration

declare name "Faust Synth";
declare author "MPlug";
declare version "1.0";
declare description "A polyphonic subtractive synthesizer with Faust";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Standard polyphonic parameters (automatically mapped from MIDI)
// freq: MIDI note number converted to frequency
// gate: note on/off trigger
// gain: velocity (normalized 0-1)
freq = hslider("[0]freq", 440, 20, 20000, 0.01);
gate = button("[1]gate");
gain = hslider("[2]gain", 0.5, 0, 1, 0.01);

// User-controllable synthesis parameters
filterCutoff = hslider("[3]Filter Cutoff [unit:Hz]", 2000, 20, 20000, 1) : si.smoo;
filterRes = hslider("[4]Resonance", 1, 0.5, 10, 0.01) : si.smoo;
attack = hslider("[5]Attack [unit:s]", 0.01, 0.001, 2, 0.001);
decay = hslider("[6]Decay [unit:s]", 0.1, 0.001, 2, 0.001);
sustain = hslider("[7]Sustain", 0.7, 0, 1, 0.01);
releaseTime = hslider("[8]Release [unit:s]", 0.3, 0.001, 4, 0.001);
masterGain = hslider("[9]Master Gain [unit:dB]", -12, -60, 0, 0.1) : ba.db2linear : si.smoo;

// Oscillator (sawtooth - harmonically rich for subtractive synthesis)
osc = os.sawtooth(freq);

// ADSR envelope using gate and velocity
envelope = en.adsr(attack, decay, sustain, releaseTime, gate) * gain;

// Voice processing chain: oscillator -> envelope -> filter
voice = osc * envelope : fi.resonlp(filterCutoff, filterRes, 1);

// Stereo output with master gain
process = voice * masterGain <: _, _;

// Effect section (applied after voices are mixed)
effect = _, _;
