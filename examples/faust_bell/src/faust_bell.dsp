// MPlug Faust Bell Synthesizer
// An FM bell synth with inharmonic partials and per-partial decay

declare name "Faust Bell";
declare author "MPlug";
declare version "1.0";
declare description "A polyphonic FM bell synthesizer";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Standard polyphonic parameters (automatically mapped from MIDI)
freq = hslider("[0]freq", 440, 20, 20000, 0.01);
gate = button("[1]gate");
gain = hslider("[2]gain", 0.5, 0, 1, 0.01);

// Bell-specific parameters
brightness = hslider("[3]Brightness", 0.7, 0, 1, 0.01) : si.smoo;
decay = hslider("[4]Decay [unit:s]", 2.0, 0.1, 10, 0.01);
modIndex = hslider("[5]Mod Index", 5, 0, 15, 0.1) : si.smoo;
inharmonicity = hslider("[6]Inharmonicity", 1.0, 0.5, 2.0, 0.01) : si.smoo;
masterGain = hslider("[7]Master Gain [unit:dB]", -12, -60, 0, 0.1) : ba.db2linear : si.smoo;

// Percussive envelope for bell - fast attack, exponential decay
bellEnv(t) = en.ar(0.001, t, gate) * gain;

// FM operator: carrier modulated by modulator
fmOp(carFreq, modFreq, idx, envTime) = os.osc(carFreq + modulator) * bellEnv(envTime)
with {
  modulator = os.osc(modFreq) * idx * modFreq;
};

// Bell partials with inharmonic frequency ratios
// Classic bell ratios: 0.5, 1, 2, 3, 4.2, 5.4 (minor third relationship)
partial1 = fmOp(freq * 0.5, freq * 0.5 * inharmonicity, modIndex * brightness, decay * 2.0) * 0.3;
partial2 = fmOp(freq, freq * 1.4 * inharmonicity, modIndex * brightness, decay) * 0.5;
partial3 = fmOp(freq * 2.0, freq * 3.0 * inharmonicity, modIndex * brightness * 0.8, decay * 0.7) * 0.4;
partial4 = fmOp(freq * 3.0, freq * 4.2 * inharmonicity, modIndex * brightness * 0.6, decay * 0.5) * 0.25;
partial5 = fmOp(freq * 4.2, freq * 5.4 * inharmonicity, modIndex * brightness * 0.4, decay * 0.35) * 0.15;
partial6 = fmOp(freq * 5.4, freq * 6.8 * inharmonicity, modIndex * brightness * 0.2, decay * 0.25) * 0.1;

// Mix all partials
voice = (partial1 + partial2 + partial3 + partial4 + partial5 + partial6) * 0.5;

// Stereo output with master gain
process = voice * masterGain <: _, _;

// Effect section (applied after voices are mixed)
effect = _, _;
