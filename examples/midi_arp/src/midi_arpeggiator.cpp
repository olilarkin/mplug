#include "midi_arpeggiator.h"

#include <algorithm>
#include <cmath>

void MPlugMidiArpeggiator::prepare(double sampleRate, int)
{
  mSampleRate = sampleRate;
  reset();
}

void MPlugMidiArpeggiator::reset()
{
  mNumHeldNotes = 0;
  mArpIndex = 0;
  mCurrentOctave = 0;
  mGoingUp = true;
  mPhase = 0.0;
  mLastNote = -1;
  mOutputEvents.clear();
}

void MPlugMidiArpeggiator::addHeldNote(int note)
{
  // Don't add duplicates
  for (std::size_t i = 0; i < mNumHeldNotes; ++i)
  {
    if (mHeldNotes[i] == note) return;
  }

  if (mNumHeldNotes < kMaxHeldNotes)
  {
    mHeldNotes[mNumHeldNotes++] = note;
    // Sort notes for consistent arpeggio order
    std::sort(mHeldNotes.begin(), mHeldNotes.begin() + mNumHeldNotes);
  }
}

void MPlugMidiArpeggiator::removeHeldNote(int note)
{
  for (std::size_t i = 0; i < mNumHeldNotes; ++i)
  {
    if (mHeldNotes[i] == note)
    {
      // Shift remaining notes
      for (std::size_t j = i; j < mNumHeldNotes - 1; ++j)
      {
        mHeldNotes[j] = mHeldNotes[j + 1];
      }
      mNumHeldNotes--;

      // Adjust arp index if needed
      if (mArpIndex >= mNumHeldNotes && mNumHeldNotes > 0)
      {
        mArpIndex = 0;
      }
      return;
    }
  }
}

int MPlugMidiArpeggiator::getNextArpNote()
{
  if (mNumHeldNotes == 0) return -1;

  const auto octaves = static_cast<int>(mOctaves.load(std::memory_order_relaxed));
  const auto dir = static_cast<Direction>(static_cast<int>(mDirection.load(std::memory_order_relaxed)));

  // Get base note
  const int baseNote = mHeldNotes[mArpIndex];
  const int note = baseNote + (mCurrentOctave * 12);

  // Advance to next note
  if (dir == Direction::Up)
  {
    mArpIndex++;
    if (mArpIndex >= mNumHeldNotes)
    {
      mArpIndex = 0;
      mCurrentOctave++;
      if (mCurrentOctave >= octaves)
      {
        mCurrentOctave = 0;
      }
    }
  }
  else if (dir == Direction::Down)
  {
    if (mArpIndex == 0)
    {
      mArpIndex = mNumHeldNotes - 1;
      if (mCurrentOctave == 0)
      {
        mCurrentOctave = octaves - 1;
      }
      else
      {
        mCurrentOctave--;
      }
    }
    else
    {
      mArpIndex--;
    }
  }
  else // UpDown
  {
    if (mGoingUp)
    {
      mArpIndex++;
      if (mArpIndex >= mNumHeldNotes)
      {
        mArpIndex = mNumHeldNotes > 1 ? mNumHeldNotes - 2 : 0;
        mCurrentOctave++;
        if (mCurrentOctave >= octaves)
        {
          mCurrentOctave = octaves - 1;
          mGoingUp = false;
        }
      }
    }
    else
    {
      if (mArpIndex == 0)
      {
        mArpIndex = mNumHeldNotes > 1 ? 1 : 0;
        if (mCurrentOctave == 0)
        {
          mGoingUp = true;
        }
        else
        {
          mCurrentOctave--;
        }
      }
      else
      {
        mArpIndex--;
      }
    }
  }

  return note;
}

void MPlugMidiArpeggiator::process(mplug::AudioInputsView, mplug::AudioOutputsView, mplug::MidiEventsView midiEvents) noexcept
{
  // Clear previous output events
  mOutputEvents.clear();

  // Process incoming MIDI events
  for (const auto& event : midiEvents)
  {
    if (event.type == mplug::MidiEvent::Type::NoteOn)
    {
      mMidiChannel = event.note.channel;
      mLastVelocity = event.note.velocity;
      addHeldNote(event.note.note);
    }
    else if (event.type == mplug::MidiEvent::Type::NoteOff)
    {
      removeHeldNote(event.note.note);

      // If no notes held, turn off last triggered note
      if (mNumHeldNotes == 0 && mLastNote >= 0)
      {
        OutputMidiEvent evt{};
        evt.offset = 0;
        evt.status = static_cast<uint8_t>(0x80 | mMidiChannel);  // Note Off
        evt.data1 = static_cast<uint8_t>(mLastNote);
        evt.data2 = 0;
        mOutputEvents.push_back(evt);
        mLastNote = -1;
      }
    }
  }

  if (mNumHeldNotes == 0) return;

  const auto rate = mRate.load(std::memory_order_relaxed);

  // Calculate phase increment per sample
  // At tempo BPM, we have (tempo/60) beats per second
  // With rate notes per beat, we have (tempo/60 * rate) notes per second
  const double notesPerSecond = (mTempo / 60.0) * rate;
  const double phaseInc = notesPerSecond / mSampleRate;

  // Check if we should trigger a new note in this block
  // For simplicity, assume a single trigger per block at phase wrap
  const double newPhase = mPhase + phaseInc * 512;  // Assume block size for now
  if (newPhase >= 1.0)
  {
    // Send note off for previous note
    if (mLastNote >= 0)
    {
      OutputMidiEvent noteOff{};
      noteOff.offset = 0;
      noteOff.status = static_cast<uint8_t>(0x80 | mMidiChannel);
      noteOff.data1 = static_cast<uint8_t>(mLastNote);
      noteOff.data2 = 0;
      mOutputEvents.push_back(noteOff);
    }

    // Get next arp note
    const int note = getNextArpNote();
    if (note >= 0 && note < 128)
    {
      OutputMidiEvent noteOn{};
      noteOn.offset = 0;
      noteOn.status = static_cast<uint8_t>(0x90 | mMidiChannel);
      noteOn.data1 = static_cast<uint8_t>(note);
      noteOn.data2 = static_cast<uint8_t>(mLastVelocity * 127.0f);
      mOutputEvents.push_back(noteOn);
      mLastNote = note;
    }

    mPhase = newPhase - std::floor(newPhase);
  }
  else
  {
    mPhase = newPhase;
  }
}

double MPlugMidiArpeggiator::getParameterValue(std::size_t index) const
{
  switch (index)
  {
    case 0: return mRate.load(std::memory_order_relaxed);
    case 1: return mOctaves.load(std::memory_order_relaxed);
    case 2: return mDirection.load(std::memory_order_relaxed);
    default: return 0.0;
  }
}

void MPlugMidiArpeggiator::setParameterValue(std::size_t index, double value)
{
  switch (index)
  {
    case 0: mRate.store(value, std::memory_order_relaxed); break;
    case 1: mOctaves.store(value, std::memory_order_relaxed); break;
    case 2: mDirection.store(value, std::memory_order_relaxed); break;
    default: break;
  }
}
