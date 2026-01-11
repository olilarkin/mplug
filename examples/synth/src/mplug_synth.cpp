#include "mplug_synth.h"

#include <mplug/mplug_dsp.h>

void MPlugSynth::prepare(double sampleRate, int maxBlockSize)
{
  mEngine.prepare(sampleRate, maxBlockSize);

  // Configure allocator
  mplug::synth::AllocatorConfig config;
  config.pitchBendRangeSemitones = 2;
  config.mpeEnabled = true;
  mEngine.configure(config);
}

void MPlugSynth::reset()
{
  mEngine.reset();
}

void MPlugSynth::process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs,
                         mplug::MidiEventsView midiEvents) noexcept
{
  // Update voice parameters from plugin parameters
  updateVoiceParameters();

  // Process through synth engine
  mEngine.process(inputs, outputs, midiEvents);

  // Apply master volume
  const float masterGain = mplug::dsp::dbToLinear(static_cast<float>(mMasterVolume.load(std::memory_order_relaxed)));
  const auto numFrames = outputs.getNumFrames();
  const auto numChannels = outputs.getNumChannels();

  for (std::size_t ch = 0; ch < numChannels; ++ch)
  {
    auto channel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
    for (std::size_t i = 0; i < numFrames; ++i)
    {
      channel.data.data[i] *= masterGain;
    }
  }
}

double MPlugSynth::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0:
      return mAttack.load(std::memory_order_relaxed);
    case 1:
      return mDecay.load(std::memory_order_relaxed);
    case 2:
      return mSustain.load(std::memory_order_relaxed);
    case 3:
      return mRelease.load(std::memory_order_relaxed);
    case 4:
      return mCutoff.load(std::memory_order_relaxed);
    case 5:
      return mResonance.load(std::memory_order_relaxed);
    case 6:
      return mEnvToFilter.load(std::memory_order_relaxed);
    case 7:
      return mMasterVolume.load(std::memory_order_relaxed);
    default:
      return 0.0;
  }
}

void MPlugSynth::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0:
      mAttack.store(value, std::memory_order_relaxed);
      break;
    case 1:
      mDecay.store(value, std::memory_order_relaxed);
      break;
    case 2:
      mSustain.store(value, std::memory_order_relaxed);
      break;
    case 3:
      mRelease.store(value, std::memory_order_relaxed);
      break;
    case 4:
      mCutoff.store(value, std::memory_order_relaxed);
      break;
    case 5:
      mResonance.store(value, std::memory_order_relaxed);
      break;
    case 6:
      mEnvToFilter.store(value, std::memory_order_relaxed);
      break;
    case 7:
      mMasterVolume.store(value, std::memory_order_relaxed);
      break;
    default:
      break;
  }
}

void MPlugSynth::updateVoiceParameters()
{
  // Build envelope parameters
  mplug::synth::ADSR::Parameters envParams;
  envParams.attackSeconds = static_cast<float>(mAttack.load(std::memory_order_relaxed));
  envParams.decaySeconds = static_cast<float>(mDecay.load(std::memory_order_relaxed));
  envParams.sustainLevel = static_cast<float>(mSustain.load(std::memory_order_relaxed)) / 100.0f;
  envParams.releaseSeconds = static_cast<float>(mRelease.load(std::memory_order_relaxed));

  // Get filter parameters
  float cutoff = static_cast<float>(mCutoff.load(std::memory_order_relaxed));
  float resonance = static_cast<float>(mResonance.load(std::memory_order_relaxed)) / 100.0f;
  float envToFilter = static_cast<float>(mEnvToFilter.load(std::memory_order_relaxed)) / 100.0f;

  // Apply to all voices
  for (std::size_t i = 0; i < kVoiceCount; ++i)
  {
    auto& voice = mEngine.voice(i);
    voice.setEnvelopeParameters(envParams);
    voice.setFilterCutoff(cutoff);
    voice.setFilterResonance(resonance);
    voice.setEnvelopeToFilter(envToFilter);
  }
}
