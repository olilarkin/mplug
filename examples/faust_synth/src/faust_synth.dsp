// MPlug Faust Synth - Simple test synth
// This tests basic MIDI-to-synth pipeline

declare name "MPlug Faust Synth";
declare author "MPlug";
declare version "1.0";
declare description "A simple polyphonic synthesizer for testing";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Standard polyphonic parameters (automatically mapped from MIDI)
freq = hslider("[0]freq", 440, 20, 20000, 0.01);
gate = button("[1]gate");
gain = hslider("[2]gain", 0.5, 0, 1, 0.01);

// Synth parameters
attack = hslider("[3]Attack [unit:s]", 0.01, 0.001, 1, 0.001);
decay = hslider("[4]Decay [unit:s]", 0.1, 0.01, 2, 0.01);
sustain = hslider("[5]Sustain", 0.7, 0, 1, 0.01);
release = hslider("[6]Release [unit:s]", 0.3, 0.01, 3, 0.01);
masterGain = hslider("[7]Master Gain [unit:dB]", -12, -60, 0, 0.1) : ba.db2linear : si.smoo;

// Simple ADSR envelope
envelope = en.adsr(attack, decay, sustain, release, gate);

// Simple oscillator (sawtooth)
osc = os.sawtooth(freq);

// Voice output
voice = osc * envelope * gain * masterGain;

// Stereo output
process = voice <: _, _;

// Effect section (pass-through)
effect = _, _;
