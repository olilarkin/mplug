// MPlug Faust Synthesizer Example
// A simple subtractive synthesizer demonstrating Faust instrument integration

declare name "Faust Synth";
declare author "MPlug";
declare version "1.0";
declare description "A simple subtractive synthesizer with Faust";

import("stdfaust.lib");

// User-controllable parameters
frequency = hslider("[0]Frequency [unit:Hz]", 440, 20, 2000, 1) : si.smoo;
filterCutoff = hslider("[1]Filter Cutoff [unit:Hz]", 2000, 20, 20000, 1) : si.smoo;
filterRes = hslider("[2]Resonance", 1, 0.5, 10, 0.01) : si.smoo;
attack = hslider("[3]Attack [unit:s]", 0.01, 0.001, 2, 0.001);
decay = hslider("[4]Decay [unit:s]", 0.1, 0.001, 2, 0.001);
sustain = hslider("[5]Sustain", 0.7, 0, 1, 0.01);
releaseTime = hslider("[6]Release [unit:s]", 0.3, 0.001, 4, 0.001);
gate = button("[7]Gate");
masterGain = hslider("[8]Master Gain [unit:dB]", -12, -60, 0, 0.1) : ba.db2linear : si.smoo;

// Oscillator (sawtooth - harmonically rich for subtractive synthesis)
osc = os.sawtooth(frequency);

// ADSR envelope
envelope = en.adsr(attack, decay, sustain, releaseTime, gate);

// Voice processing chain: oscillator -> envelope -> filter
voice = osc * envelope : fi.resonlp(filterCutoff, filterRes, 1);

// Stereo output with master gain
process = voice * masterGain <: _, _;
