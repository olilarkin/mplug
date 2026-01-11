// MPlug Faust Effect Example
// A simple effect with gain, filter, and drive

declare name "Faust Effect";
declare author "MPlug";
declare version "1.0";
declare description "A simple effect demonstrating Faust integration in MPlug";

import("stdfaust.lib");

// Parameters with metadata
gain = hslider("[0]Gain [unit:dB]", 0, -60, 12, 0.1) : si.smoo;
filterFreq = hslider("[1]Filter Freq [unit:Hz]", 1000, 20, 20000, 1) : si.smoo;
filterQ = hslider("[2]Resonance", 0.707, 0.1, 10, 0.01) : si.smoo;
drive = hslider("[3]Drive", 0, 0, 1, 0.01) : si.smoo;
mix = hslider("[4]Dry/Wet", 1, 0, 1, 0.01) : si.smoo;

// Soft clipping distortion
softclip(x) = x : min(1) : max(-1);
distortion(amount, x) = x * (1 - amount) + (ma.tanh(x * (1 + amount * 10)) * (1 - amount * 0.5)) * amount;

// Processing chain: gain -> drive -> filter -> mix
process = par(i, 2, channel) with {
  channel(x) = dry, wet : *(1 - mix), *(mix) : +
  with {
    dry = x;
    gained = x * ba.db2linear(gain);
    driven = distortion(drive, gained);
    filtered = driven : fi.resonlp(filterFreq, filterQ, 1);
    wet = filtered;
  };
};
