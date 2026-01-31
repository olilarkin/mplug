#include "drum_machine.h"

#include <algorithm>
#include <cmath>

void MPlugDrumMachine::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;

  // Initialize parameters to defaults
  for (std::size_t i = 0; i < pCount; ++i)
  {
    mParams[i].store(parameterInfo(i).defaultValue, std::memory_order_relaxed);
  }

  reset();
}

void MPlugDrumMachine::reset()
{
  for (auto& voice : mVoices)
  {
    voice.active = false;
    voice.envelope = 0.0f;
    voice.clickEnvelope = 0.0f;
    voice.pitchEnvelope = 0.0f;
    voice.filterState = 0.0f;
  }
  mNoiseState = 12345;
}

float MPlugDrumMachine::nextNoise()
{
  // LCG noise generator
  mNoiseState = mNoiseState * 1664525u + 1013904223u;
  return (static_cast<float>(mNoiseState) / static_cast<float>(0xFFFFFFFF)) * 2.0f - 1.0f;
}

float MPlugDrumMachine::nextFilteredNoise(DrumVoice& voice)
{
  // Simple one-pole highpass filter for brighter noise
  const float noise = nextNoise();
  const float filtered = noise - voice.filterState;
  voice.filterState = noise * (1.0f - voice.filterCoef) + voice.filterState * voice.filterCoef;
  return filtered;
}

float MPlugDrumMachine::calcDecayCoef(double decayTime) const
{
  // Calculate coefficient for exponential decay
  // Reaches ~0.001 (-60dB) after decayTime seconds
  return static_cast<float>(std::exp(-6.91 / (decayTime * mSampleRate)));
}

void MPlugDrumMachine::handleNoteOn(int note, float velocity)
{
  // Map MIDI notes to drum sounds
  // C1 (36) = Kick, D1 (38) / E1 (40) = Snare
  // F#1 (42) = Closed HiHat, G#1 (44) = Pedal HiHat, A#1 (46) = Open HiHat
  // C2-G2 (48-55) = Toms (low to high)

  DrumType drumType = Kick;
  int busIndex = 0;
  float baseFreq = 60.0f;
  float decayCoef = 0.999f;
  float clickDecayCoef = 0.99f;
  float pitchDecayCoef = 0.99f;
  float noiseAmount = 0.0f;
  float clickAmount = 0.0f;
  float toneAmount = 0.0f;
  float filterCoef = 0.5f;

  if (note == 36) // Kick
  {
    drumType = Kick;
    busIndex = 1;
    baseFreq = static_cast<float>(getParam(pKickPitch));
    decayCoef = calcDecayCoef(getParam(pKickDecay));
    pitchDecayCoef = calcDecayCoef(getParam(pKickPitchDecay));
    clickAmount = static_cast<float>(getParam(pKickClick) / 100.0);

    // Click envelope is very short (5-20ms)
    clickDecayCoef = calcDecayCoef(0.01);
  }
  else if (note == 38 || note == 40) // Snare
  {
    drumType = Snare;
    busIndex = 2;
    baseFreq = static_cast<float>(getParam(pSnarePitch));
    decayCoef = calcDecayCoef(getParam(pSnareDecay));
    noiseAmount = static_cast<float>(getParam(pSnareNoise) / 100.0);
    clickAmount = static_cast<float>(getParam(pSnareSnap) / 100.0);

    // Snappy noise has faster decay than main body
    clickDecayCoef = calcDecayCoef(getParam(pSnareDecay) * 0.3);
    pitchDecayCoef = calcDecayCoef(0.03); // Fast pitch decay for snare
  }
  else if (note == 42 || note == 44 || note == 46) // HiHat
  {
    drumType = HiHat;
    busIndex = 3;

    // Different decay for closed (42), pedal (44), and open (46)
    if (note == 42)
    {
      decayCoef = calcDecayCoef(getParam(pHiHatClosedDecay));
    }
    else if (note == 44)
    {
      decayCoef = calcDecayCoef(getParam(pHiHatClosedDecay) * 1.5); // Pedal slightly longer
    }
    else
    {
      decayCoef = calcDecayCoef(getParam(pHiHatOpenDecay));
    }

    // Filter coefficient from color parameter (higher = brighter)
    const auto colorHz = getParam(pHiHatColor);
    filterCoef = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159 * colorHz / mSampleRate));

    toneAmount = static_cast<float>(getParam(pHiHatTone) / 100.0);
    baseFreq = 800.0f; // Metallic tone frequency for hihat
  }
  else if (note >= 48 && note <= 55) // Toms
  {
    drumType = Tom;
    busIndex = 4;

    // Base frequency varies by which tom (low to high)
    const float tomBasePitch = 80.0f + (note - 48) * 25.0f;
    // Apply pitch offset from parameter
    const auto pitchOffset = getParam(pTomPitch);
    baseFreq = tomBasePitch * std::pow(2.0f, static_cast<float>(pitchOffset) / 12.0f);

    decayCoef = calcDecayCoef(getParam(pTomDecay));
    pitchDecayCoef = calcDecayCoef(getParam(pTomPitchDecay));
  }
  else
  {
    return; // Ignore other notes
  }

  // Find a free voice or steal the one with lowest envelope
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
    voice->clickEnvelope = 1.0f;
    voice->pitchEnvelope = 1.0f;
    voice->baseFrequency = baseFreq;
    voice->frequency = baseFreq;
    voice->decayCoef = decayCoef;
    voice->clickDecayCoef = clickDecayCoef;
    voice->pitchDecayCoef = pitchDecayCoef;
    voice->filterState = 0.0f;
    voice->filterCoef = filterCoef;
    voice->busIndex = busIndex;
    voice->drumType = drumType;
    voice->noiseAmount = noiseAmount;
    voice->clickAmount = clickAmount;
    voice->toneAmount = toneAmount;
    voice->midiNote = note;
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

  const auto volumeDb = getParam(pVolume);
  const auto volume = static_cast<float>(std::pow(10.0, volumeDb / 20.0));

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
    if (!voice.active)
      continue;

    // Calculate output channels
    const auto leftCh = static_cast<uint32_t>(voice.busIndex * 2);
    const auto rightCh = leftCh + 1;
    const uint32_t mainLeft = 0;
    const uint32_t mainRight = 1;

    if (leftCh >= numChannels)
      continue;
    const bool hasRight = (rightCh < numChannels);
    const bool hasMain = (mainRight < numChannels);

    auto outLeft = outputs.getChannel(leftCh);
    auto outRight = hasRight ? outputs.getChannel(rightCh) : outLeft;
    auto mainL = (voice.busIndex != 0 && hasMain) ? outputs.getChannel(mainLeft) : outLeft;
    auto mainR = (voice.busIndex != 0 && hasMain) ? outputs.getChannel(mainRight) : outRight;

    constexpr float twoPi = 6.283185307f;

    for (auto frame = 0u; frame < numFrames; ++frame)
    {
      float sample = 0.0f;

      switch (voice.drumType)
      {
        case Kick:
        {
          // Kick: sine wave with pitch envelope + transient click
          const auto pitchMod = 1.0f + voice.pitchEnvelope * 3.0f; // Pitch sweeps down from 4x
          voice.frequency = voice.baseFrequency * pitchMod;

          const auto phaseInc = voice.frequency / static_cast<float>(mSampleRate);
          const float sine = std::sin(voice.phase * twoPi);

          // Main body
          sample = sine * voice.envelope;

          // Add click (short burst of higher harmonics)
          if (voice.clickAmount > 0.0f)
          {
            const float click = std::sin(voice.phase * twoPi * 8.0f) + std::sin(voice.phase * twoPi * 12.0f);
            sample += click * voice.clickEnvelope * voice.clickAmount * 0.3f;
          }

          voice.phase += phaseInc;
          if (voice.phase >= 1.0f)
            voice.phase -= 1.0f;

          voice.pitchEnvelope *= voice.pitchDecayCoef;
          voice.clickEnvelope *= voice.clickDecayCoef;
          break;
        }

        case Snare:
        {
          // Snare: sine + noise with adjustable mix + snappy transient
          const auto pitchMod = 1.0f + voice.pitchEnvelope * 0.5f;
          voice.frequency = voice.baseFrequency * pitchMod;

          const auto phaseInc = voice.frequency / static_cast<float>(mSampleRate);
          const float sine = std::sin(voice.phase * twoPi);
          const float noise = nextNoise();

          // Mix body (sine) and noise based on parameter
          const float bodyMix = 1.0f - voice.noiseAmount;
          sample = (sine * bodyMix + noise * voice.noiseAmount) * voice.envelope;

          // Add snappy transient (extra noise burst at start)
          if (voice.clickAmount > 0.0f)
          {
            sample += noise * voice.clickEnvelope * voice.clickAmount * 0.5f;
          }

          voice.phase += phaseInc;
          if (voice.phase >= 1.0f)
            voice.phase -= 1.0f;

          voice.pitchEnvelope *= voice.pitchDecayCoef;
          voice.clickEnvelope *= voice.clickDecayCoef;
          break;
        }

        case HiHat:
        {
          // HiHat: filtered noise with optional metallic tone
          float noise = nextFilteredNoise(voice);

          // Optionally add metallic tone (mix of inharmonic frequencies)
          if (voice.toneAmount > 0.0f)
          {
            const auto phaseInc = voice.baseFrequency / static_cast<float>(mSampleRate);
            // Multiple inharmonic partials for metallic sound
            const float tone = std::sin(voice.phase * twoPi) * 0.4f + std::sin(voice.phase * twoPi * 2.37f) * 0.3f +
                               std::sin(voice.phase * twoPi * 4.13f) * 0.2f + std::sin(voice.phase * twoPi * 6.89f) * 0.1f;

            sample = (noise * (1.0f - voice.toneAmount) + tone * voice.toneAmount) * voice.envelope;

            voice.phase += phaseInc;
            if (voice.phase >= 1.0f)
              voice.phase -= 1.0f;
          }
          else
          {
            sample = noise * voice.envelope;
          }
          break;
        }

        case Tom:
        {
          // Tom: sine wave with pitch envelope (like kick but different range)
          const auto pitchMod = 1.0f + voice.pitchEnvelope * 1.5f; // Less extreme than kick
          voice.frequency = voice.baseFrequency * pitchMod;

          const auto phaseInc = voice.frequency / static_cast<float>(mSampleRate);
          const float sine = std::sin(voice.phase * twoPi);

          sample = sine * voice.envelope;

          // Add slight noise for attack
          sample += nextNoise() * voice.envelope * voice.envelope * 0.1f;

          voice.phase += phaseInc;
          if (voice.phase >= 1.0f)
            voice.phase -= 1.0f;

          voice.pitchEnvelope *= voice.pitchDecayCoef;
          break;
        }
      }

      // Apply velocity and master volume
      sample *= voice.velocity * volume;

      // Apply main envelope decay
      voice.envelope *= voice.decayCoef;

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
  if (index < pCount)
  {
    return mParams[index].load(std::memory_order_relaxed);
  }
  return 0.0;
}

void MPlugDrumMachine::setParameterValue(std::size_t index, double value)
{
  if (index < pCount)
  {
    mParams[index].store(value, std::memory_order_relaxed);
  }
}
