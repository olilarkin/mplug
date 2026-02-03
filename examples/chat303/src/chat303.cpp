#include "chat303.h"

#include <algorithm>
#include <cmath>

void Chat303::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
  mOscillator.setSampleRate(sampleRate);
  mFilter.setSampleRate(sampleRate);

  // Initialize parameters to defaults
  for (std::size_t i = 0; i < pCount; ++i)
  {
    mParams[i].store(parameterInfo(i).defaultValue, std::memory_order_relaxed);
  }

  // Set slide rate (303 has approximately 60ms slide time for full range)
  // Rate in semitones per sample - should cover ~12 semitones in 60ms
  constexpr double kSlideTimeSeconds = 0.06;
  constexpr double kSlideRangeSemitones = 12.0;
  mSlideRate = static_cast<float>(kSlideRangeSemitones / (kSlideTimeSeconds * sampleRate));

  reset();
}

void Chat303::reset()
{
  mGateOpen = false;
  mVelocity = 0.0f;
  mAccentActive = false;
  mSlideActive = false;
  mEnvelope = 0.0f;
  mFilterEnvelope = 0.0f;
  mCurrentPitch = 36.0f;
  mTargetPitch = 36.0f;
  mOscillator.reset();
  mFilter.reset();
}

float Chat303::calcDecayCoef(double decayTime) const
{
  // Calculate coefficient for exponential decay
  // Reaches ~0.001 (-60dB) after decayTime seconds
  return static_cast<float>(std::exp(-6.91 / (decayTime * mSampleRate)));
}

void Chat303::handleNoteOn(int note, float velocity)
{
  // 303-style: high velocity (>0.8) triggers accent
  // Slide is triggered if a note is already playing
  mAccentActive = velocity > 0.8f;
  mSlideActive = mGateOpen;

  // Set target pitch
  mTargetPitch = static_cast<float>(note);

  // If not sliding, immediately set current pitch
  if (!mSlideActive)
  {
    mCurrentPitch = mTargetPitch;
  }

  // Trigger envelopes
  mEnvelope = 1.0f;
  mFilterEnvelope = 1.0f;

  mVelocity = velocity;
  mGateOpen = true;
}

void Chat303::handleNoteOff(int note)
{
  // Only respond to note-off for the currently playing note
  if (static_cast<float>(note) == mTargetPitch)
  {
    mGateOpen = false;
    // 303 doesn't have release - envelope just continues to decay
  }
}

void Chat303::process(mplug::AudioInputsView, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept
{
  // Process incoming MIDI events
  for (const auto& event : midiEvents)
  {
    if (event.type == mplug::MidiEvent::Type::NoteOn && event.note.velocity > 0.0f)
    {
      handleNoteOn(event.note.note, event.note.velocity);
    }
    else if (event.type == mplug::MidiEvent::Type::NoteOff ||
             (event.type == mplug::MidiEvent::Type::NoteOn && event.note.velocity == 0.0f))
    {
      handleNoteOff(event.note.note);
    }
  }

  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = outputs.getNumChannels();

  // Get parameters
  const auto waveformParam = getParam(pWaveform);
  const auto cutoffHz = static_cast<float>(getParam(pCutoff));
  const auto resonance = static_cast<float>(getParam(pResonance) / 100.0);
  const auto envMod = static_cast<float>(getParam(pEnvMod) / 100.0);
  const auto decayTime = getParam(pDecay);
  const auto accentAmount = static_cast<float>(getParam(pAccent) / 100.0);
  const auto volumeDb = getParam(pVolume);
  const auto volume = static_cast<float>(std::pow(10.0, volumeDb / 20.0));

  // Update waveform
  auto waveform = waveformParam < 0.5 ? mplug::synth::Oscillator::Waveform::Saw : mplug::synth::Oscillator::Waveform::Square;
  if (waveform != mCurrentWaveform)
  {
    mCurrentWaveform = waveform;
    mOscillator.setWaveform(waveform);
  }

  // Calculate decay coefficients
  mEnvDecayCoef = calcDecayCoef(decayTime);
  // Filter envelope decays faster (about 1/3 of amplitude envelope)
  mFilterEnvDecayCoef = calcDecayCoef(decayTime * 0.35);

  // Get output channels
  auto leftChannel = outputs.getChannel(0);
  auto rightChannel = numChannels > 1 ? outputs.getChannel(1) : leftChannel;

  for (auto frame = 0u; frame < numFrames; ++frame)
  {
    // Apply slide (portamento)
    if (mSlideActive && mCurrentPitch != mTargetPitch)
    {
      float diff = mTargetPitch - mCurrentPitch;
      float step = std::copysign(mSlideRate, diff);

      if (std::abs(diff) < std::abs(step))
      {
        mCurrentPitch = mTargetPitch;
      }
      else
      {
        mCurrentPitch += step;
      }
    }

    // Convert pitch to frequency
    float frequency = mplug::synth::midiNoteToFrequency(mCurrentPitch);

    // Generate oscillator output
    float oscOutput = mOscillator.process(frequency);

    // Calculate accent multiplier
    float accentMult = mAccentActive ? (1.0f + accentAmount) : 1.0f;

    // Calculate filter cutoff with envelope modulation
    // 303 envelope opens the filter, with accent increasing the effect
    float envModAmount = envMod * accentMult;
    float filterEnvValue = mFilterEnvelope * envModAmount;

    // Cutoff modulation: base cutoff + envelope * mod amount * range
    // The envelope can add up to 4 octaves (16x frequency)
    float modulatedCutoff = cutoffHz * (1.0f + filterEnvValue * 15.0f);
    modulatedCutoff = std::clamp(modulatedCutoff, 20.0f, 18000.0f);

    // Set filter parameters
    // 303 resonance goes into self-oscillation territory
    float filterRes = std::min(resonance * 0.99f, 0.99f);
    mFilter.setParameters(modulatedCutoff, filterRes);

    // Filter the oscillator
    float filtered = mFilter.processLowpass(oscOutput);

    // Apply amplitude envelope with accent boost
    float ampEnvelope = mEnvelope * (mAccentActive ? (1.0f + accentAmount * 0.5f) : 1.0f);

    // Final output
    float sample = filtered * ampEnvelope * volume * 0.5f;

    // Apply envelope decay
    mEnvelope *= mEnvDecayCoef;
    mFilterEnvelope *= mFilterEnvDecayCoef;

    // Cut off very quiet signals
    if (mEnvelope < 0.0001f)
    {
      mEnvelope = 0.0f;
    }
    if (mFilterEnvelope < 0.0001f)
    {
      mFilterEnvelope = 0.0f;
    }

    // Output to both channels
    leftChannel.getSample(0, frame) = sample;
    if (numChannels > 1)
    {
      rightChannel.getSample(0, frame) = sample;
    }
  }
}

double Chat303::getParameterValue(std::size_t index) const
{
  if (index < pCount)
  {
    return mParams[index].load(std::memory_order_relaxed);
  }
  return 0.0;
}

void Chat303::setParameterValue(std::size_t index, double value)
{
  if (index < pCount)
  {
    mParams[index].store(value, std::memory_order_relaxed);
  }
}
