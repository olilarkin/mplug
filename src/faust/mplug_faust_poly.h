// MPlug Faust Polyphony Support
// Provides polyphonic DSP wrapping using Faust's mydsp_poly

#pragma once

#include <mplug/mplug_types.h>

#include <faust/dsp/dsp.h>
#include <faust/dsp/poly-dsp.h>
#include <faust/gui/meta.h>

// On Windows, Faust's JSONUIDecoder.h (included by poly-dsp.h) defines snprintf as a macro
// for _snprintf, which breaks std::snprintf in every header included after this one.
#if defined(_WIN32) && defined(snprintf)
  #undef snprintf
#endif

#include <cmath>
#include <regex>
#include <string>

namespace mplug::faust
{

// Default number of polyphonic voices
constexpr int kDefaultVoiceCount = 8;

// Metadata extractor to detect polyphony settings from Faust DSP
// Looks for: declare options "[midi:on][nvoices:N]"
class PolyMetaExtractor : public Meta
{
public:
  void declare(const char* key, const char* value) override
  {
    if (std::string(key) == "options")
    {
      std::string options(value);

      // Check for midi:on
      if (options.find("midi:on") != std::string::npos)
      {
        mHasMidi = true;
      }

      // Extract nvoices:N
      std::regex nvoicesRegex(R"(\[nvoices:(\d+)\])");
      std::smatch match;
      if (std::regex_search(options, match, nvoicesRegex))
      {
        mVoiceCount = std::stoi(match[1].str());
      }
    }
  }

  int getVoiceCount() const { return mVoiceCount; }
  bool hasMidiOption() const { return mHasMidi; }
  bool isPolyphonic() const { return mVoiceCount > 0 || mHasMidi; }

private:
  int mVoiceCount = 0;
  bool mHasMidi = false;
};

// Wrapper around Faust's mydsp_poly for easier integration
class PolyDSPWrapper
{
public:
  // Create polyphonic DSP from a monophonic DSP instance
  // Note: Takes ownership of the DSP pointer
  PolyDSPWrapper(dsp* monoDsp, int nvoices = kDefaultVoiceCount)
      : mVoiceCount(nvoices)
  {
    // mydsp_poly takes ownership of the dsp pointer and will delete it
    // control=true enables dynamic voice allocation via MIDI
    // group=true groups voice parameters under a single "Voices" tab
    mPolyDsp = std::make_unique<mydsp_poly>(monoDsp, nvoices, true, true);
  }

  ~PolyDSPWrapper() = default;

  // Non-copyable
  PolyDSPWrapper(const PolyDSPWrapper&) = delete;
  PolyDSPWrapper& operator=(const PolyDSPWrapper&) = delete;

  // Movable
  PolyDSPWrapper(PolyDSPWrapper&&) = default;
  PolyDSPWrapper& operator=(PolyDSPWrapper&&) = default;

  // Initialize DSP
  void init(int sampleRate) { mPolyDsp->init(sampleRate); }

  // Clear internal state
  void instanceClear() { mPolyDsp->instanceClear(); }

  // Process audio
  void compute(int count, float** inputs, float** outputs) { mPolyDsp->compute(count, inputs, outputs); }

  // Build user interface (for parameter extraction)
  void buildUserInterface(UI* ui) { mPolyDsp->buildUserInterface(ui); }

  // Get metadata
  void metadata(Meta* m) { mPolyDsp->metadata(m); }

  // MIDI note events
  void keyOn(int channel, int pitch, int velocity) { mPolyDsp->keyOn(channel, pitch, velocity); }

  void keyOff(int channel, int pitch, int velocity) { mPolyDsp->keyOff(channel, pitch, velocity); }

  // MIDI control events
  void ctrlChange(int channel, int ctrl, int value) { mPolyDsp->ctrlChange(channel, ctrl, value); }

  // Pitch bend (-8192 to 8191, center = 0)
  void pitchWheel(int channel, int wheel) { mPolyDsp->pitchWheel(channel, wheel); }

  // Key pressure (aftertouch)
  void keyPress(int channel, int pitch, int press) { mPolyDsp->keyPress(channel, pitch, press); }

  // Channel pressure
  void chanPress(int channel, int press) { mPolyDsp->chanPress(channel, press); }

  // Program change
  void progChange(int channel, int pgm) { mPolyDsp->progChange(channel, pgm); }

  // All notes off (panic)
  void allNotesOff(bool hard = false) { mPolyDsp->allNotesOff(hard); }

  // Query methods
  int getNumInputs() const { return mPolyDsp->getNumInputs(); }
  int getNumOutputs() const { return mPolyDsp->getNumOutputs(); }
  int getVoiceCount() const { return mVoiceCount; }

  // Get underlying poly DSP (for advanced use)
  mydsp_poly* getPolyDsp() { return mPolyDsp.get(); }

private:
  std::unique_ptr<mydsp_poly> mPolyDsp;
  int mVoiceCount;
};

// Utility: Convert MIDI note number to frequency
inline double midiNoteToFrequency(int note)
{
  return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

// Utility: Convert MIDI velocity (0-127) to normalized float (0.0-1.0)
inline float midiVelocityToFloat(int velocity)
{
  return static_cast<float>(velocity) / 127.0f;
}

// Utility: Convert normalized float (0.0-1.0) to MIDI velocity (0-127)
inline int floatToMidiVelocity(float value)
{
  return static_cast<int>(value * 127.0f);
}

// Utility: Convert normalized pitch bend (-1.0 to 1.0) to MIDI pitch wheel (-8192 to 8191)
inline int normalizedPitchBendToMidi(float value)
{
  return static_cast<int>(value * 8191.0f);
}

// Utility: Convert MIDI pitch wheel (-8192 to 8191) to normalized (-1.0 to 1.0)
inline float midiPitchWheelToNormalized(int wheel)
{
  return static_cast<float>(wheel) / 8191.0f;
}

} // namespace mplug::faust
