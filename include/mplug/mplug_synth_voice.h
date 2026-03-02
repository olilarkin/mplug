#pragma once

// MPlug Synth Voice Types
//
// Core types for synthesizer voices:
// - VoiceControl enum for control signal types
// - ControlRamp for sample-accurate parameter ramping
// - VoiceBase optional base class for voices

#include <mplug/mplug_types.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace mplug::synth
{

/// Control inputs available to every voice
/// These are provided as sample-accurate ramps for smooth modulation
enum class VoiceControl : std::size_t
{
  Gate,      // 0 = off, 1 = on (triggers envelope)
  Pitch,     // MIDI note number (can be fractional for portamento)
  PitchBend, // Pitch bend offset in semitones
  Pressure,  // Per-note aftertouch / channel pressure (0.0-1.0)
  Timbre,    // MPE timbre / CC74 (0.0-1.0)
  Count
};

constexpr std::size_t kVoiceControlCount = static_cast<std::size_t>(VoiceControl::Count);

/// Sample-accurate control ramp for smooth parameter changes
/// Allows glide/portamento and sample-accurate event timing
struct ControlRamp
{
  float startValue = 0.0f;
  float endValue = 0.0f;
  int transitionStart = 0; // Sample index where ramp begins
  int transitionEnd = 0;   // Sample index where ramp ends

  /// Check if this ramp is constant (no transition)
  constexpr bool isConstant() const noexcept
  {
    return startValue == endValue || transitionStart >= transitionEnd;
  }

  /// Get interpolated value at sample index within a block
  constexpr float valueAt(int sampleIndex) const noexcept
  {
    if (sampleIndex <= transitionStart)
      return startValue;
    if (sampleIndex >= transitionEnd)
      return endValue;

    float t = static_cast<float>(sampleIndex - transitionStart) / static_cast<float>(transitionEnd - transitionStart);
    return startValue + t * (endValue - startValue);
  }

  /// Set to constant value (no ramping)
  void setConstant(float value) noexcept
  {
    startValue = value;
    endValue = value;
    transitionStart = 0;
    transitionEnd = 0;
  }

  /// Set ramp target with timing
  void setTarget(float target, int startOffset, int durationSamples) noexcept
  {
    startValue = endValue; // Continue from current end value
    endValue = target;
    transitionStart = startOffset;
    transitionEnd = startOffset + durationSamples;
  }

  /// Advance state after processing a block
  void advanceBlock(int blockSize) noexcept
  {
    // If transition completed, make value constant
    if (transitionEnd <= blockSize)
    {
      startValue = endValue;
      transitionStart = 0;
      transitionEnd = 0;
    }
    else
    {
      // Shift transition times
      transitionStart = std::max(0, transitionStart - blockSize);
      transitionEnd = std::max(0, transitionEnd - blockSize);
    }
  }

  /// Write ramp to buffer for voices that want pre-rendered control signals
  void writeTo(std::span<float> buffer) const noexcept
  {
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
      buffer[i] = valueAt(static_cast<int>(i));
    }
  }
};

/// Array of control ramps for a voice - one per VoiceControl type
using VoiceInputs = std::array<ControlRamp, kVoiceControlCount>;

/// Helper to access control ramp by enum
inline ControlRamp& getControl(VoiceInputs& inputs, VoiceControl ctrl)
{
  return inputs[static_cast<std::size_t>(ctrl)];
}

inline const ControlRamp& getControl(const VoiceInputs& inputs, VoiceControl ctrl)
{
  return inputs[static_cast<std::size_t>(ctrl)];
}

/// Voice state for allocator tracking
enum class VoiceState : uint8_t
{
  Free,     // Voice is not producing sound
  Active,   // Voice is playing (gate on)
  Releasing // Voice is in release phase (gate off, but still sounding)
};

/// Optional base class for synthesizer voices
/// Provides common state tracking - can also use Voice concept directly
/// Template parameter Sample controls the audio output type (float or double)
template<typename Sample = float>
class VoiceBase
{
public:
  virtual ~VoiceBase() = default;

  // Required interface - must be implemented by derived classes
  virtual void trigger(float velocity, bool isRetrigger) = 0;
  virtual void release() = 0;
  virtual bool isActive() const = 0;
  virtual void process(VoiceInputs& inputs, std::span<Sample> output, int numFrames) noexcept = 0;

  // Optional overrides
  virtual void setSampleRate(double sampleRate) { mSampleRate = sampleRate; }
  virtual void setControl(int controlNumber, float value)
  {
    (void)controlNumber;
    (void)value;
  }

  // State accessors (for allocator)
  int64_t lastTriggeredTime() const { return mLastTriggeredTime; }
  uint8_t assignedNote() const { return mAssignedNote; }
  uint8_t assignedChannel() const { return mAssignedChannel; }
  float lastVelocity() const { return mLastVelocity; }
  VoiceState state() const { return mState; }

  // Methods for VoiceAllocator - not for direct use
  void setAssignment(uint8_t channel, uint8_t note, float velocity, int64_t time)
  {
    mAssignedChannel = channel;
    mAssignedNote = note;
    mLastVelocity = velocity;
    mLastTriggeredTime = time;
    mState = VoiceState::Active;
  }

  void markReleasing() { mState = VoiceState::Releasing; }
  void markFree() { mState = VoiceState::Free; }

protected:
  double mSampleRate = 44100.0;
  int64_t mLastTriggeredTime = -1;
  uint8_t mAssignedNote = 0;
  uint8_t mAssignedChannel = 0;
  float mLastVelocity = 0.0f;
  VoiceState mState = VoiceState::Free;
};

} // namespace mplug::synth
