#pragma once

// MPlug Synthesizer Engine
//
// Modern C++20 polyphonic synthesizer engine with MPE support.
// Inspired by iPlug2's MidiSynth/VoiceAllocator architecture.
//
// Usage:
//   #include <mplug/mplug_synth.h>
//
//   class MyVoice : public mplug::synth::VoiceBase<> { ... };
//
//   class MySynth {
//     mplug::synth::SynthEngine<MyVoice, 8> mEngine;
//     void process(AudioInputsView in, AudioOutputsView out, MidiEventsView midi) {
//       mEngine.process(in, out, midi);
//     }
//   };

#include "mplug_synth_dsp.h"
#include "mplug_synth_voice.h"
#include "mplug_types.h"

#include <algorithm>
#include <array>
#include <bitset>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace mplug::synth
{

// ============================================================================
// Voice Concept
// ============================================================================

/// Concept defining the interface for a synthesizer voice
/// The voice's SampleType (detected via SampleTypeOf, defaults to float) determines
/// the audio output buffer type.
template<typename T>
concept Voice = requires(T& voice, const T& constVoice, VoiceInputs& inputs)
{
  // Lifecycle
  { voice.trigger(float{}, bool{}) } -> std::same_as<void>;
  { voice.release() } -> std::same_as<void>;

  // State query
  { constVoice.isActive() } -> std::convertible_to<bool>;

  // Processing - renders into output buffer (should accumulate, not replace)
  { voice.process(inputs, std::declval<std::span<mplug::SampleTypeOf<T>>>(), int{}) } noexcept -> std::same_as<void>;

  // Configuration
  { voice.setSampleRate(double{}) } -> std::same_as<void>;
};

// ============================================================================
// Allocator Configuration
// ============================================================================

/// Voice allocation strategy when all voices are busy
enum class AllocationStrategy
{
  RoundRobin,   // Cycle through voices, steal in order
  OldestFirst,  // Steal the oldest triggered voice
  ReleasedFirst // Prefer stealing voices in release phase
};

/// Configuration for the voice allocator
struct AllocatorConfig
{
  AllocationStrategy strategy = AllocationStrategy::ReleasedFirst;
  int pitchBendRangeSemitones = 2;       // Standard pitch bend range
  double noteGlideTimeSeconds = 0.0;     // Portamento time for pitch
  double controlGlideTimeSeconds = 0.01; // Smoothing for pitch bend, pressure, etc.
  bool mpeEnabled = true;                // Enable MPE (per-note expression)
};

// ============================================================================
// Voice Allocator
// ============================================================================

/// Voice allocator - manages a pool of voices with MPE support
template<typename VoiceType, std::size_t MaxVoices>
  requires Voice<VoiceType>
class VoiceAllocator
{
public:
  VoiceAllocator()
  {
    // Initialize all voice inputs to zero
    for (auto& inputs : mVoiceInputs)
    {
      for (auto& ramp : inputs)
      {
        ramp.setConstant(0.0f);
      }
    }
  }

  void configure(const AllocatorConfig& config) { mConfig = config; }
  const AllocatorConfig& config() const { return mConfig; }

  void setSampleRate(double sampleRate)
  {
    mSampleRate = sampleRate;
    for (auto& voice : mVoices)
    {
      voice.setSampleRate(sampleRate);
    }
    recalculateGlideSamples();
  }

  /// Process a note on event
  void noteOn(uint8_t channel, uint8_t note, float velocity, int sampleOffset, int64_t sampleTime)
  {
    // Find a voice to use
    std::size_t voiceIndex = findVoiceForNoteOn(channel, note, sampleTime);

    // Check if this is a retrigger (same note already playing)
    bool isRetrigger = (mVoices[voiceIndex].assignedNote() == note && mVoices[voiceIndex].assignedChannel() == channel &&
                        mVoices[voiceIndex].isActive());

    // Assign voice
    mVoices[voiceIndex].setAssignment(channel, note, velocity, sampleTime);

    // Set up control ramps
    auto& inputs = mVoiceInputs[voiceIndex];

    // Gate on
    getControl(inputs, VoiceControl::Gate).setTarget(1.0f, sampleOffset, 0);

    // Pitch with optional glide
    float targetPitch = static_cast<float>(note);
    if (mNoteGlideSamples > 0 && isRetrigger)
    {
      getControl(inputs, VoiceControl::Pitch).setTarget(targetPitch, sampleOffset, mNoteGlideSamples);
    }
    else
    {
      getControl(inputs, VoiceControl::Pitch).setConstant(targetPitch);
    }

    // Reset pitch bend for this voice (will be set by channel state if MPE)
    if (!mConfig.mpeEnabled || channel == 0 || channel == 15)
    {
      // Non-MPE or master channel - use channel pitch bend state
      getControl(inputs, VoiceControl::PitchBend).setConstant(mChannelPitchBend[channel]);
    }
    else
    {
      // MPE member channel - combine master and member pitch bend
      float combinedBend = mChannelPitchBend[0] + mChannelPitchBend[channel];
      getControl(inputs, VoiceControl::PitchBend).setConstant(combinedBend);
    }

    // Pressure and timbre from channel state
    getControl(inputs, VoiceControl::Pressure).setConstant(mChannelPressure[channel]);
    getControl(inputs, VoiceControl::Timbre).setConstant(mChannelTimbre[channel]);

    // Trigger the voice
    mVoices[voiceIndex].trigger(velocity, isRetrigger);

    // Track note for sustain pedal
    if (mSustainPedalDown)
    {
      mSustainedNotes.set(note);
    }
  }

  /// Process a note off event
  void noteOff(uint8_t channel, uint8_t note, int sampleOffset)
  {
    // If sustain pedal is down, mark note as sustained but don't release yet
    if (mSustainPedalDown)
    {
      mSustainedNotes.set(note);
      return;
    }

    // Find voice(s) playing this note
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (mVoices[i].assignedNote() == note && mVoices[i].assignedChannel() == channel && mVoices[i].isActive())
      {
        // Set gate to 0
        getControl(mVoiceInputs[i], VoiceControl::Gate).setTarget(0.0f, sampleOffset, 0);
        mVoices[i].markReleasing();
        mVoices[i].release();
      }
    }
  }

  /// Process pitch bend (in semitones)
  void pitchBend(uint8_t channel, float semitones, int sampleOffset)
  {
    mChannelPitchBend[channel] = semitones;

    // Apply to voices on this channel (or all if MPE master)
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      bool shouldApply = false;
      float bendValue = semitones;

      if (mConfig.mpeEnabled)
      {
        if (channel == 0 || channel == 15)
        {
          // Master channel - apply to all voices, combined with their member bend
          shouldApply = true;
          bendValue = semitones + mChannelPitchBend[mVoices[i].assignedChannel()];
        }
        else if (mVoices[i].assignedChannel() == channel)
        {
          // Member channel - combine with master
          shouldApply = true;
          bendValue = mChannelPitchBend[0] + semitones;
        }
      }
      else
      {
        // Non-MPE - apply to voices on this channel
        shouldApply = (mVoices[i].assignedChannel() == channel);
      }

      if (shouldApply && mVoices[i].isActive())
      {
        getControl(mVoiceInputs[i], VoiceControl::PitchBend).setTarget(bendValue, sampleOffset, mControlGlideSamples);
      }
    }
  }

  /// Process pressure/aftertouch
  void pressure(uint8_t channel, uint8_t note, float value, int sampleOffset)
  {
    mChannelPressure[channel] = value;

    // Apply to matching voices
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (mVoices[i].isActive())
      {
        bool match = (note == 255)
                       ? (mVoices[i].assignedChannel() == channel)                                                // Channel pressure
                       : (mVoices[i].assignedNote() == note && mVoices[i].assignedChannel() == channel); // Poly aftertouch

        if (match)
        {
          getControl(mVoiceInputs[i], VoiceControl::Pressure).setTarget(value, sampleOffset, mControlGlideSamples);
        }
      }
    }
  }

  /// Process timbre (MPE CC74)
  void timbre(uint8_t channel, float value, int sampleOffset)
  {
    mChannelTimbre[channel] = value;

    // Apply to voices on this channel
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (mVoices[i].assignedChannel() == channel && mVoices[i].isActive())
      {
        getControl(mVoiceInputs[i], VoiceControl::Timbre).setTarget(value, sampleOffset, mControlGlideSamples);
      }
    }
  }

  /// Set sustain pedal state
  void setSustainPedal(bool down)
  {
    if (mSustainPedalDown && !down)
    {
      // Pedal released - release all sustained notes
      for (std::size_t note = 0; note < 128; ++note)
      {
        if (mSustainedNotes.test(note))
        {
          for (std::size_t i = 0; i < MaxVoices; ++i)
          {
            if (mVoices[i].assignedNote() == note && mVoices[i].isActive())
            {
              getControl(mVoiceInputs[i], VoiceControl::Gate).setTarget(0.0f, 0, 0);
              mVoices[i].markReleasing();
              mVoices[i].release();
            }
          }
        }
      }
      mSustainedNotes.reset();
    }
    mSustainPedalDown = down;
  }

  using Sample = mplug::SampleTypeOf<VoiceType>;

  /// Process all voices, accumulating into output buffers
  void processVoices(std::span<Sample> leftOutput, std::span<Sample> rightOutput, int numFrames)
  {
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      // Only process if voice is active AND not marked free (panic can mark free while envelope is active)
      if (mVoices[i].isActive() && mVoices[i].state() != VoiceState::Free)
      {
        // Process voice into left channel (mono voice, we'll copy to right)
        mVoices[i].process(mVoiceInputs[i], leftOutput, numFrames);

        // Check if voice finished
        if (!mVoices[i].isActive())
        {
          mVoices[i].markFree();
        }
      }

      // Advance control ramps
      for (auto& ramp : mVoiceInputs[i])
      {
        ramp.advanceBlock(numFrames);
      }
    }

    // Copy left to right for stereo
    if (leftOutput.data() != rightOutput.data())
    {
      std::copy(leftOutput.begin(), leftOutput.end(), rightOutput.begin());
    }
  }

  /// Kill all voices immediately (panic)
  void panic()
  {
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      getControl(mVoiceInputs[i], VoiceControl::Gate).setConstant(0.0f);
      mVoices[i].markFree();
    }
    mSustainedNotes.reset();
    mSustainPedalDown = false;
  }

  /// Release all voices (let envelopes finish)
  void allNotesOff()
  {
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (mVoices[i].isActive())
      {
        getControl(mVoiceInputs[i], VoiceControl::Gate).setConstant(0.0f);
        mVoices[i].markReleasing();
        mVoices[i].release();
      }
    }
    mSustainedNotes.reset();
  }

  /// Get voice by index
  VoiceType& voice(std::size_t index) { return mVoices[index]; }
  const VoiceType& voice(std::size_t index) const { return mVoices[index]; }

  /// Get number of currently active voices
  std::size_t activeVoiceCount() const
  {
    std::size_t count = 0;
    for (const auto& voice : mVoices)
    {
      if (voice.isActive())
        ++count;
    }
    return count;
  }

private:
  std::array<VoiceType, MaxVoices> mVoices;
  std::array<VoiceInputs, MaxVoices> mVoiceInputs;

  AllocatorConfig mConfig;
  double mSampleRate = 44100.0;
  int mNoteGlideSamples = 0;
  int mControlGlideSamples = 0;

  std::size_t mNextVoiceIndex = 0; // For round-robin

  // Sustain pedal state
  bool mSustainPedalDown = false;
  std::bitset<128> mSustainedNotes;

  // Per-channel state for MPE
  std::array<float, 16> mChannelPitchBend = {};
  std::array<float, 16> mChannelPressure = {};
  std::array<float, 16> mChannelTimbre = {};

  std::size_t findVoiceForNoteOn(uint8_t channel, uint8_t note, int64_t sampleTime)
  {
    // First, check if this note is already playing (for retrigger)
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (mVoices[i].assignedNote() == note && mVoices[i].assignedChannel() == channel && mVoices[i].isActive())
      {
        return i;
      }
    }

    // Find a free voice
    for (std::size_t i = 0; i < MaxVoices; ++i)
    {
      if (!mVoices[i].isActive())
      {
        return i;
      }
    }

    // No free voices - need to steal one
    return findVoiceToSteal(sampleTime);
  }

  std::size_t findVoiceToSteal(int64_t sampleTime)
  {
    std::size_t candidate = 0;
    int64_t candidateTime = sampleTime;
    bool foundReleasing = false;

    switch (mConfig.strategy)
    {
      case AllocationStrategy::RoundRobin:
        candidate = mNextVoiceIndex;
        mNextVoiceIndex = (mNextVoiceIndex + 1) % MaxVoices;
        break;

      case AllocationStrategy::OldestFirst:
        for (std::size_t i = 0; i < MaxVoices; ++i)
        {
          if (mVoices[i].lastTriggeredTime() < candidateTime)
          {
            candidateTime = mVoices[i].lastTriggeredTime();
            candidate = i;
          }
        }
        break;

      case AllocationStrategy::ReleasedFirst:
        // First pass: find oldest releasing voice
        for (std::size_t i = 0; i < MaxVoices; ++i)
        {
          if (mVoices[i].state() == VoiceState::Releasing)
          {
            if (!foundReleasing || mVoices[i].lastTriggeredTime() < candidateTime)
            {
              candidateTime = mVoices[i].lastTriggeredTime();
              candidate = i;
              foundReleasing = true;
            }
          }
        }
        // If no releasing voices, fall back to oldest
        if (!foundReleasing)
        {
          for (std::size_t i = 0; i < MaxVoices; ++i)
          {
            if (mVoices[i].lastTriggeredTime() < candidateTime)
            {
              candidateTime = mVoices[i].lastTriggeredTime();
              candidate = i;
            }
          }
        }
        break;
    }

    return candidate;
  }

  void recalculateGlideSamples()
  {
    mNoteGlideSamples = static_cast<int>(mConfig.noteGlideTimeSeconds * mSampleRate);
    mControlGlideSamples = static_cast<int>(mConfig.controlGlideTimeSeconds * mSampleRate);
  }
};

// ============================================================================
// Synth Engine
// ============================================================================

/// Main synthesizer engine - processes MIDI events and renders audio
template<typename VoiceType, std::size_t MaxVoices = 8>
  requires Voice<VoiceType>
class SynthEngine
{
public:
  using Sample = mplug::SampleTypeOf<VoiceType>;

  SynthEngine() = default;

  void configure(const AllocatorConfig& config) { mAllocator.configure(config); }
  const AllocatorConfig& config() const { return mAllocator.config(); }

  void prepare(double sampleRate, int maxBlockSize)
  {
    mSampleRate = sampleRate;
    mMaxBlockSize = maxBlockSize;
    mAllocator.setSampleRate(sampleRate);
    mSampleTime = 0;
    mTempBuffer.resize(static_cast<std::size_t>(maxBlockSize), Sample{0});
  }

  void reset()
  {
    mAllocator.panic();
    mSampleTime = 0;
  }

  /// Process audio with MIDI events (sample-accurate)
  void process(AudioInputs<Sample> inputs, AudioOutputs<Sample> outputs, MidiEventsView midiEvents) noexcept
  {
    (void)inputs; // Synths typically don't use audio input

    const auto numFrames = static_cast<int>(outputs.getNumFrames());
    if (numFrames == 0)
      return;

    // Clear output buffers
    outputs.clear();

    // Get output channel spans
    auto leftChannel = outputs.getChannel(0);
    auto rightChannel = outputs.getNumChannels() > 1 ? outputs.getChannel(1) : leftChannel;

    std::span<Sample> leftOut(leftChannel.data.data, static_cast<std::size_t>(numFrames));
    std::span<Sample> rightOut(rightChannel.data.data, static_cast<std::size_t>(numFrames));

    // Process MIDI events at their sample offsets for sample-accurate timing
    int lastEventOffset = 0;

    for (const auto& event : midiEvents)
    {
      int eventOffset = std::clamp(event.sampleOffset, 0, numFrames);

      // Process audio up to this event
      if (eventOffset > lastEventOffset)
      {
        int framesToProcess = eventOffset - lastEventOffset;
        auto leftSpan = leftOut.subspan(static_cast<std::size_t>(lastEventOffset), static_cast<std::size_t>(framesToProcess));
        auto rightSpan = rightOut.subspan(static_cast<std::size_t>(lastEventOffset), static_cast<std::size_t>(framesToProcess));
        mAllocator.processVoices(leftSpan, rightSpan, framesToProcess);
      }

      // Handle the MIDI event
      handleMidiEvent(event, eventOffset - lastEventOffset);
      lastEventOffset = eventOffset;
    }

    // Process remaining audio after last event
    if (lastEventOffset < numFrames)
    {
      int framesToProcess = numFrames - lastEventOffset;
      auto leftSpan = leftOut.subspan(static_cast<std::size_t>(lastEventOffset), static_cast<std::size_t>(framesToProcess));
      auto rightSpan = rightOut.subspan(static_cast<std::size_t>(lastEventOffset), static_cast<std::size_t>(framesToProcess));
      mAllocator.processVoices(leftSpan, rightSpan, framesToProcess);
    }

    mSampleTime += numFrames;
  }

  /// Access the voice allocator for advanced configuration
  VoiceAllocator<VoiceType, MaxVoices>& allocator() { return mAllocator; }
  const VoiceAllocator<VoiceType, MaxVoices>& allocator() const { return mAllocator; }

  /// Access a specific voice
  VoiceType& voice(std::size_t index) { return mAllocator.voice(index); }
  const VoiceType& voice(std::size_t index) const { return mAllocator.voice(index); }

  /// Get number of active voices
  std::size_t activeVoiceCount() const { return mAllocator.activeVoiceCount(); }

private:
  VoiceAllocator<VoiceType, MaxVoices> mAllocator;
  double mSampleRate = 44100.0;
  int mMaxBlockSize = 512;
  int64_t mSampleTime = 0;
  std::vector<Sample> mTempBuffer;

  void handleMidiEvent(const MidiEvent& event, int sampleOffset)
  {
    switch (event.type)
    {
      case MidiEvent::Type::NoteOn:
        if (event.note.velocity > 0.0f)
        {
          mAllocator.noteOn(event.note.channel, event.note.note, event.note.velocity, sampleOffset,
                           mSampleTime + sampleOffset);
        }
        else
        {
          // Note on with velocity 0 is note off
          mAllocator.noteOff(event.note.channel, event.note.note, sampleOffset);
        }
        break;

      case MidiEvent::Type::NoteOff:
        mAllocator.noteOff(event.note.channel, event.note.note, sampleOffset);
        break;

      case MidiEvent::Type::PitchBend:
      {
        // Convert normalized (-1 to 1) to semitones
        float semitones = event.pitchBend.value * static_cast<float>(mAllocator.config().pitchBendRangeSemitones);
        mAllocator.pitchBend(event.pitchBend.channel, semitones, sampleOffset);
        break;
      }

      case MidiEvent::Type::Aftertouch:
        mAllocator.pressure(event.aftertouch.channel, event.aftertouch.note, event.aftertouch.pressure, sampleOffset);
        break;

      case MidiEvent::Type::ChannelPressure:
        // 255 = apply to all notes on channel
        mAllocator.pressure(event.channelPressure.channel, 255, event.channelPressure.pressure, sampleOffset);
        break;

      case MidiEvent::Type::ControlChange:
        if (event.control.controller == 74)
        {
          // CC74 = Timbre (MPE)
          mAllocator.timbre(event.control.channel, event.control.value, sampleOffset);
        }
        else if (event.control.controller == 64)
        {
          // CC64 = Sustain pedal
          mAllocator.setSustainPedal(event.control.value > 0.5f);
        }
        else if (event.control.controller == 123)
        {
          // CC123 = All notes off
          mAllocator.allNotesOff();
        }
        else if (event.control.controller == 120)
        {
          // CC120 = All sound off (panic)
          mAllocator.panic();
        }
        break;
    }
  }
};

} // namespace mplug::synth
