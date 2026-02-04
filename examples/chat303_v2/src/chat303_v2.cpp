#include "chat303_v2.h"

#include <rosic_AcidPattern.h>
#include <rosic_AcidSequencer.h>
#include <rosic_Open303.h>

#include <algorithm>
#include <cmath>

Chat303V2::Chat303V2()
  : mSynth(std::make_unique<rosic::Open303>())
{
  // Initialize parameters to defaults
  for (std::size_t i = 0; i < pCount; ++i)
  {
    mParams[i].store(parameterInfo(i).defaultValue, std::memory_order_relaxed);
  }
}

Chat303V2::~Chat303V2() = default;

void Chat303V2::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
  mSynth->setSampleRate(sampleRate);

  // Set up Open303's internal sequencer in KEY_SYNC mode
  // It will start when we send a noteOn and use the pattern data
  mSynth->sequencer.setMode(rosic::AcidSequencer::KEY_SYNC);
  mSynth->sequencer.setSampleRate(sampleRate);

  // Allocate delay buffer (max 1 second)
  const auto maxDelaySamples = static_cast<std::size_t>(sampleRate);
  mDelayBufferL.resize(maxDelaySamples, 0.0f);
  mDelayBufferR.resize(maxDelaySamples, 0.0f);
  mDelayWritePos = 0;

  // Apply initial parameters
  updateSynthParameters();
  updateSequencerPattern();

  reset();
}

void Chat303V2::reset()
{
  mSynth->allNotesOff();
  mCurrentNote = -1;
  mWasPlaying = false;
  mLastStep = -1;
  mStepPhase = 0.0;

  // Clear delay buffers
  std::fill(mDelayBufferL.begin(), mDelayBufferL.end(), 0.0f);
  std::fill(mDelayBufferR.begin(), mDelayBufferR.end(), 0.0f);
  mDelayWritePos = 0;

  // Reset distortion lowpass
  mDistLowpassState = 0.0f;
}

void Chat303V2::updateSequencerPattern()
{
  // Decode step parameters and update Open303's sequencer pattern
  // Pattern 0 is used for playback
  auto* pattern = mSynth->sequencer.getPattern(0);
  if (!pattern)
  {
    return;
  }

  // Get the base octave shift from the Octave parameter
  const int octaveShift = static_cast<int>(getParam(pOctave));

  for (int step = 0; step < 16; ++step)
  {
    const auto stepValue = static_cast<int>(getParam(static_cast<Param>(pStep0 + step)));

    // Decode packed value: bits 0-7 = note (0=rest, 1-128=MIDI), bit 8 = accent, bit 9 = slide
    const int noteValue = stepValue & 0xFF;
    const bool accent = (stepValue & 0x100) != 0;
    const bool slide = (stepValue & 0x200) != 0;
    const bool gate = noteValue > 0;

    if (gate)
    {
      // Convert MIDI note to key (0-12) and octave
      // MIDI 36 = C2 (our base octave 0), so:
      // key = (midiNote - 36) % 12
      // octave = (midiNote - 36) / 12
      const int midiNote = noteValue - 1; // noteValue 1 = MIDI 0, noteValue 37 = MIDI 36 (C2)
      const int key = midiNote % 12;
      const int octave = (midiNote / 12) - 3 + octaveShift; // Apply octave shift

      pattern->setKey(step, key);
      pattern->setOctave(step, octave);
    }
    else
    {
      pattern->setKey(step, 0);
      pattern->setOctave(step, 0);
    }

    pattern->setAccent(step, accent);
    pattern->setSlide(step, slide);
    pattern->setGate(step, gate);
  }
}

void Chat303V2::updateSynthParameters()
{
  // Core 303 parameters
  mSynth->setWaveform(getParam(pWaveform));
  mSynth->setTuning(getParam(pTuning));
  mSynth->setCutoff(getParam(pCutoff));
  mSynth->setResonance(getParam(pResonance));
  mSynth->setEnvMod(getParam(pEnvMod));
  mSynth->setDecay(getParam(pDecay));
  mSynth->setAccent(getParam(pAccent));
  mSynth->setVolume(getParam(pVolume));

  // Extended 303 parameters (Devil Fish style)
  mSynth->setSlideTime(getParam(pSlideTime));
  mSynth->setAccentDecay(getParam(pAccentDecay));
  mSynth->setFeedbackHighpass(getParam(pFeedbackHPF));
  mSynth->setNormalAttack(getParam(pSoftAttack));

  // Update distortion tone lowpass coefficient
  const double toneHz = getParam(pDistTone);
  const double toneNorm = 1.0 - std::exp(-2.0 * M_PI * toneHz / mSampleRate);
  mDistLowpassCoef = static_cast<float>(toneNorm);

  // Update delay time
  const double delayMs = getParam(pDelayTime);
  mDelaySamples = static_cast<int>((delayMs / 1000.0) * mSampleRate);
  mDelaySamples = std::clamp(mDelaySamples, 1, static_cast<int>(mDelayBufferL.size()) - 1);
}

float Chat303V2::processDistortion(float input) noexcept
{
  const bool enabled = getParam(pDistEnable) >= 0.5;
  if (!enabled)
  {
    return input;
  }

  const auto driveDb = static_cast<float>(getParam(pDistDrive));
  const auto mix = static_cast<float>(getParam(pDistMix) / 100.0);

  // Apply drive gain
  const float gain = std::pow(10.0f, driveDb / 20.0f);
  float driven = std::tanh(input * gain);

  // Apply tone lowpass
  mDistLowpassState += mDistLowpassCoef * (driven - mDistLowpassState);
  driven = mDistLowpassState;

  // Mix dry/wet
  return input * (1.0f - mix) + driven * mix;
}

void Chat303V2::processDelay(float& left, float& right) noexcept
{
  const bool enabled = getParam(pDelayEnable) >= 0.5;
  if (!enabled)
  {
    return;
  }

  const auto feedback = static_cast<float>(getParam(pDelayFeedback) / 100.0);
  const auto mix = static_cast<float>(getParam(pDelayMix) / 100.0);

  const int bufferSize = static_cast<int>(mDelayBufferL.size());

  // Read from delay buffer
  int readPos = mDelayWritePos - mDelaySamples;
  if (readPos < 0)
  {
    readPos += bufferSize;
  }

  const float delayedL = mDelayBufferL[readPos];
  const float delayedR = mDelayBufferR[readPos];

  // Write to delay buffer with feedback
  mDelayBufferL[mDelayWritePos] = left + delayedL * feedback;
  mDelayBufferR[mDelayWritePos] = right + delayedR * feedback;

  // Advance write position
  mDelayWritePos = (mDelayWritePos + 1) % bufferSize;

  // Mix output
  left = left * (1.0f - mix) + delayedL * mix;
  right = right * (1.0f - mix) + delayedR * mix;
}

void Chat303V2::process(mplug::AudioInputsView, mplug::AudioOutputsView outputs, mplug::MidiEventsView) noexcept
{
  // Update synth parameters
  updateSynthParameters();

  // Get tempo and compute step increment per sample
  const double tempo = getParam(pTempo);
  mSynth->sequencer.setTempo(tempo);

  // Update sequencer pattern (in case parameters changed)
  updateSequencerPattern();

  // Handle play/stop state
  const bool isPlaying = getParam(pPlaying) >= 0.5;

  if (isPlaying && !mWasPlaying)
  {
    // Start playing: send noteOn to trigger KEY_SYNC sequencer
    // Use C3 (MIDI 48) as the base note - pattern notes are relative to this
    mSynth->noteOn(48, 100, 0.0);
    mCurrentNote = 48;
    mStepPhase = 0.0;
  }
  else if (!isPlaying && mWasPlaying)
  {
    // Stop playing: send noteOff
    if (mCurrentNote >= 0)
    {
      mSynth->noteOn(mCurrentNote, 0, 0.0);
      mCurrentNote = -1;
    }
    mSynth->sequencer.stop();
    mStepPhase = 0.0;
  }
  mWasPlaying = isPlaying;

  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = outputs.getNumChannels();

  // Calculate step increment per sample
  // 16 steps = 4 beats, so steps per second = (tempo / 60) * 4
  const double stepsPerSecond = (tempo / 60.0) * 4.0;
  const double stepIncrement = stepsPerSecond / mSampleRate;

  // Get output channels
  auto leftChannel = outputs.getChannel(0);
  auto rightChannel = numChannels > 1 ? outputs.getChannel(1) : leftChannel;

  for (auto frame = 0u; frame < numFrames; ++frame)
  {
    // Get sample from Open303 (mono)
    // The sequencer runs inside getSample() when in KEY_SYNC mode
    auto sample = static_cast<float>(mSynth->getSample());

    // Apply distortion
    sample = processDistortion(sample);

    // Convert to stereo for delay
    float left = sample;
    float right = sample;

    // Apply stereo delay
    processDelay(left, right);

    // Output
    leftChannel.getSample(0, frame) = left;
    if (numChannels > 1)
    {
      rightChannel.getSample(0, frame) = right;
    }

    // Track step position for UI sync
    if (isPlaying)
    {
      mStepPhase += stepIncrement;
      if (mStepPhase >= 16.0)
      {
        mStepPhase -= 16.0;
      }
    }
  }

  // Update step position output parameter for UI sync
  if (isPlaying)
  {
    const int currentStep = static_cast<int>(mStepPhase) % 16;
    if (currentStep != mLastStep)
    {
      mParams[pStepPosition].store(static_cast<double>(currentStep), std::memory_order_relaxed);
      mLastStep = currentStep;
    }
  }
}

double Chat303V2::getParameterValue(std::size_t index) const
{
  if (index < pCount)
  {
    return mParams[index].load(std::memory_order_relaxed);
  }
  return 0.0;
}

void Chat303V2::setParameterValue(std::size_t index, double value)
{
  if (index < pCount)
  {
    mParams[index].store(value, std::memory_order_relaxed);
  }
}
