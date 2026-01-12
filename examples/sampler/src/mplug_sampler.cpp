#include "mplug_sampler.h"

#include <mplug/mplug_dsp.h>
#include <sfizz.hpp>

#include <algorithm>
#include <cstring>

MPlugSampler::MPlugSampler()
    : mSfizz(std::make_unique<sfz::Sfizz>())
{
}

MPlugSampler::~MPlugSampler() = default;

void MPlugSampler::prepare(double sampleRate, int maxBlockSize)
{
  mSampleRate = sampleRate;
  mMaxBlockSize = maxBlockSize;

  // Allocate audio buffers
  mLeftBuffer.resize(static_cast<std::size_t>(maxBlockSize));
  mRightBuffer.resize(static_cast<std::size_t>(maxBlockSize));
  mBufferPtrs[0] = mLeftBuffer.data();
  mBufferPtrs[1] = mRightBuffer.data();

  // Configure sfizz
  mSfizz->setSampleRate(static_cast<float>(sampleRate));
  mSfizz->setSamplesPerBlock(maxBlockSize);

  // Apply initial parameter settings
  updateSfizzParameters();
}

void MPlugSampler::reset()
{
  if (mSfizz)
  {
    mSfizz->allSoundOff();
  }
}

void MPlugSampler::process(mplug::AudioInputsView /*inputs*/, mplug::AudioOutputsView outputs,
                           mplug::MidiEventsView midiEvents) noexcept
{
  const auto numFrames = outputs.getNumFrames();
  if (numFrames == 0)
  {
    return;
  }

  // Clear output buffers
  std::memset(mLeftBuffer.data(), 0, numFrames * sizeof(float));
  std::memset(mRightBuffer.data(), 0, numFrames * sizeof(float));

  // Process MIDI events
  for (const auto& event : midiEvents)
  {
    const int delay = static_cast<int>(event.sampleOffset);

    switch (event.type)
    {
      case mplug::MidiEvent::Type::NoteOn:
        if (event.note.velocity > 0)
        {
          mSfizz->noteOn(delay, event.note.note, static_cast<int>(event.note.velocity * 127.0f));
        }
        else
        {
          // Note on with velocity 0 is note off
          mSfizz->noteOff(delay, event.note.note, 0);
        }
        break;

      case mplug::MidiEvent::Type::NoteOff:
        mSfizz->noteOff(delay, event.note.note, static_cast<int>(event.note.velocity * 127.0f));
        break;

      case mplug::MidiEvent::Type::ControlChange:
        mSfizz->cc(delay, event.control.controller, static_cast<int>(event.control.value * 127.0f));
        break;

      case mplug::MidiEvent::Type::PitchBend:
      {
        // Convert from normalized -1 to 1 to MIDI pitch bend range -8192 to 8191
        int pitchBendValue = static_cast<int>(event.pitchBend.value * 8191.0f);
        mSfizz->pitchWheel(delay, pitchBendValue);
        break;
      }

      case mplug::MidiEvent::Type::ChannelPressure:
        mSfizz->channelAftertouch(delay, static_cast<int>(event.channelPressure.pressure * 127.0f));
        break;

      case mplug::MidiEvent::Type::Aftertouch:
        mSfizz->polyAftertouch(delay, event.aftertouch.note, static_cast<int>(event.aftertouch.pressure * 127.0f));
        break;

      default:
        break;
    }
  }

  // Render audio from sfizz
  mSfizz->renderBlock(mBufferPtrs.data(), numFrames, 1);

  // Apply master volume and copy to output
  const float masterGain = mplug::dsp::dbToLinear(static_cast<float>(mMasterVolume.load(std::memory_order_relaxed)));

  const std::size_t numChannels = std::min(static_cast<std::size_t>(outputs.getNumChannels()), static_cast<std::size_t>(2));

  for (std::size_t ch = 0; ch < numChannels; ++ch)
  {
    auto outputChannel = outputs.getChannel(static_cast<choc::buffer::ChannelCount>(ch));
    const float* sourceBuffer = (ch == 0) ? mLeftBuffer.data() : mRightBuffer.data();

    for (std::size_t i = 0; i < numFrames; ++i)
    {
      outputChannel.data.data[i] = sourceBuffer[i] * masterGain;
    }
  }
}

double MPlugSampler::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0:
      return mMasterVolume.load(std::memory_order_relaxed);
    case 1:
      return mVoices.load(std::memory_order_relaxed);
    case 2:
      return mSampleQuality.load(std::memory_order_relaxed);
    case 3:
      return mPitchBendRange.load(std::memory_order_relaxed);
    default:
      return 0.0;
  }
}

void MPlugSampler::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0:
      mMasterVolume.store(value, std::memory_order_relaxed);
      break;
    case 1:
      mVoices.store(value, std::memory_order_relaxed);
      // Update sfizz voice count (control thread operation)
      if (mSfizz)
      {
        mSfizz->setNumVoices(static_cast<int>(value));
      }
      break;
    case 2:
      mSampleQuality.store(value, std::memory_order_relaxed);
      // Update sfizz sample quality
      if (mSfizz)
      {
        mSfizz->setSampleQuality(sfz::Sfizz::ProcessLive, static_cast<int>(value));
      }
      break;
    case 3:
      mPitchBendRange.store(value, std::memory_order_relaxed);
      // Pitch bend range is typically set via SFZ opcodes, not runtime API
      break;
    default:
      break;
  }
}

bool MPlugSampler::loadSfzFile(const std::string& path)
{
  std::lock_guard<std::mutex> lock(mControlMutex);

  if (!mSfizz)
  {
    return false;
  }

  bool success = mSfizz->loadSfzFile(path);
  mInstrumentLoaded.store(success, std::memory_order_release);

  if (success)
  {
    updateSfizzParameters();
  }

  return success;
}

bool MPlugSampler::loadSfzString(const std::string& virtualPath, const std::string& sfzContent)
{
  std::lock_guard<std::mutex> lock(mControlMutex);

  if (!mSfizz)
  {
    return false;
  }

  bool success = mSfizz->loadSfzString(virtualPath, sfzContent);
  mInstrumentLoaded.store(success, std::memory_order_release);

  if (success)
  {
    updateSfizzParameters();
  }

  return success;
}

int MPlugSampler::getNumActiveVoices() const
{
  if (!mSfizz)
  {
    return 0;
  }
  return mSfizz->getNumActiveVoices();
}

int MPlugSampler::getNumRegions() const
{
  if (!mSfizz)
  {
    return 0;
  }
  return mSfizz->getNumRegions();
}

bool MPlugSampler::isInstrumentLoaded() const
{
  return mInstrumentLoaded.load(std::memory_order_acquire);
}

void MPlugSampler::updateSfizzParameters()
{
  if (!mSfizz)
  {
    return;
  }

  mSfizz->setNumVoices(static_cast<int>(mVoices.load(std::memory_order_relaxed)));
  mSfizz->setSampleQuality(sfz::Sfizz::ProcessLive, static_cast<int>(mSampleQuality.load(std::memory_order_relaxed)));
  mSfizz->setVolume(0.0f); // Master volume handled separately for better control
}
