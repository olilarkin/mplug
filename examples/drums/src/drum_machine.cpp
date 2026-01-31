#include "drum_machine.h"

#include <algorithm>
#include <cmath>

void MPlugDrumMachine::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
  reset();
}

void MPlugDrumMachine::reset()
{
  for (auto& voice : mVoices)
  {
    voice.active = false;
    voice.envelope = 0.0f;
  }
  mNoiseState = 12345;
}

float MPlugDrumMachine::nextNoise()
{
  // Simple LCG noise generator
  mNoiseState = mNoiseState * 1664525u + 1013904223u;
  return (static_cast<float>(mNoiseState) / static_cast<float>(0xFFFFFFFF)) * 2.0f - 1.0f;
}

void MPlugDrumMachine::handleNoteOn(int note, float velocity)
{
  // Map MIDI notes to drum sounds
  // C1 (36) = Kick, D1 (38) = Snare, F#1 (42) = HiHat, C2-G2 (48-55) = Toms
  int drumType = 0;
  int busIndex = 0;
  float freq = 60.0f;
  float freqDecay = 0.5f;

  if (note == 36) // Kick
  {
    drumType = 0;
    busIndex = 1;
    freq = 60.0f;
    freqDecay = 0.8f;
  }
  else if (note == 38 || note == 40) // Snare
  {
    drumType = 1;
    busIndex = 2;
    freq = 180.0f;
    freqDecay = 0.3f;
  }
  else if (note == 42 || note == 44 || note == 46) // HiHat
  {
    drumType = 2;
    busIndex = 3;
    freq = 0.0f; // Noise only
    freqDecay = 0.0f;
  }
  else if (note >= 48 && note <= 55) // Toms
  {
    drumType = 3;
    busIndex = 4;
    freq = 80.0f + (note - 48) * 20.0f;
    freqDecay = 0.5f;
  }
  else
  {
    return; // Ignore other notes
  }

  // Find a free voice or steal the oldest
  DrumVoice* voice = nullptr;
  float lowestEnv = 2.0f;

  for (auto& v : mVoices)
  {
    if (!v.active)
    {
      voice = &v;
      break;
    }
    if (v.envelope < lowestEnv)
    {
      lowestEnv = v.envelope;
      voice = &v;
    }
  }

  if (voice)
  {
    voice->active = true;
    voice->velocity = velocity;
    voice->phase = 0.0f;
    voice->envelope = 1.0f;
    voice->frequency = freq;
    voice->freqDecay = freqDecay;
    voice->busIndex = busIndex;
    voice->drumType = drumType;
  }
}

void MPlugDrumMachine::process(mplug::AudioInputsView, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept
{
  // Process incoming MIDI events
  for (const auto& event : midiEvents)
  {
    if (event.type == mplug::MidiEvent::Type::NoteOn)
    {
      handleNoteOn(event.note.note, event.note.velocity);
    }
    // Drums don't respond to note off (they decay naturally)
  }

  const auto volumeDb = mVolumeDb.load(std::memory_order_relaxed);
  const auto decay = mDecay.load(std::memory_order_relaxed);

  const auto volume = static_cast<float>(std::pow(10.0, volumeDb / 20.0));
  const auto decayCoef = static_cast<float>(std::exp(-1.0 / (decay * mSampleRate)));

  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = outputs.getNumChannels();

  // Clear all output channels
  for (auto ch = 0u; ch < numChannels; ++ch)
  {
    auto channel = outputs.getChannel(ch);
    for (auto frame = 0u; frame < numFrames; ++frame)
    {
      channel.getSample(0, frame) = 0.0f;
    }
  }

  // Process each active voice
  for (auto& voice : mVoices)
  {
    if (!voice.active) continue;

    // Calculate which output channels this voice should use
    // Bus 0 = channels 0-1, Bus 1 = channels 2-3, etc.
    const auto leftCh = static_cast<uint32_t>(voice.busIndex * 2);
    const auto rightCh = leftCh + 1;

    // Also output to main bus (bus 0)
    const uint32_t mainLeft = 0;
    const uint32_t mainRight = 1;

    // Ensure channels exist
    if (leftCh >= numChannels) continue;
    const bool hasRight = (rightCh < numChannels);
    const bool hasMain = (mainRight < numChannels);

    auto outLeft = outputs.getChannel(leftCh);
    auto outRight = hasRight ? outputs.getChannel(rightCh) : outLeft;
    auto mainL = (voice.busIndex != 0 && hasMain) ? outputs.getChannel(mainLeft) : outLeft;
    auto mainR = (voice.busIndex != 0 && hasMain) ? outputs.getChannel(mainRight) : outRight;

    const float twoPi = 6.283185307f;

    for (auto frame = 0u; frame < numFrames; ++frame)
    {
      float sample = 0.0f;

      if (voice.drumType == 2) // HiHat - pure noise
      {
        sample = nextNoise() * voice.envelope * voice.velocity;
      }
      else
      {
        // Oscillator + pitch envelope
        const auto pitchEnv = std::pow(voice.envelope, voice.freqDecay);
        const auto freq = voice.frequency * (1.0f + pitchEnv * 2.0f);
        const auto phaseInc = static_cast<float>(freq / mSampleRate);

        // Sine wave for body
        sample = std::sin(voice.phase * twoPi) * voice.envelope * voice.velocity;

        // Add noise for snare
        if (voice.drumType == 1)
        {
          sample = sample * 0.5f + nextNoise() * voice.envelope * voice.velocity * 0.5f;
        }

        voice.phase += phaseInc;
        if (voice.phase >= 1.0f) voice.phase -= 1.0f;
      }

      // Apply volume and decay
      sample *= volume;
      voice.envelope *= decayCoef;

      // Output to dedicated bus
      outLeft.getSample(0, frame) += sample;
      if (hasRight)
      {
        outRight.getSample(0, frame) += sample;
      }

      // Also output to main bus (unless we're already on main)
      if (voice.busIndex != 0 && hasMain)
      {
        mainL.getSample(0, frame) += sample;
        mainR.getSample(0, frame) += sample;
      }
    }

    // Deactivate voice when envelope is low enough
    if (voice.envelope < 0.0001f)
    {
      voice.active = false;
    }
  }
}

double MPlugDrumMachine::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0: return mVolumeDb.load(std::memory_order_relaxed);
    case 1: return mDecay.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void MPlugDrumMachine::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mVolumeDb.store(value, std::memory_order_relaxed); break;
    case 1: mDecay.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
