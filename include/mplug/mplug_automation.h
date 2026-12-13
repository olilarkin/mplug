#pragma once

#include "mplug_plugin.h"
#include "mplug_types.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace mplug
{

// Sample-accurate parameter automation.
//
// Hosts of the CLAP, VST3, AudioUnit v2 and AudioUnit v3 formats timestamp
// parameter changes with a sample offset into the block they belong to. A
// format wrapper collects those changes into an AutomationProcessor and calls
// AutomationProcessor::process() in place of the plugin's own process().
//
// A plugin that opts in by declaring
//   static constexpr bool sampleAccurateAutomation() { return true; }
// has its block split at every parameter change: each change is applied with
// setParameterValue() and the audio, MIDI and transport for the part of the
// block that follows it are processed by a separate process() call. The plugin
// needs no other changes; it sees shorter blocks wherever the host automates.
//
// A plugin that does not opt in is processed once per block, with every change
// in the block applied before process(), as hosts without timestamps do it.
//
// Host ramps (AudioUnit ramped parameter events, and the linear segments
// between VST3 automation points) are followed in steps of
// kParameterRampStepFrames for a plugin that opts in. A plugin that does not
// opt in gets the value a ramp reaches by the end of each block. A ramp may run
// on into later blocks. A ramp on a stepped parameter holds its value and jumps
// to the target at the ramp's end, in whichever block that falls.

// Frames between the values set while following a host parameter ramp
inline constexpr uint32_t kParameterRampStepFrames = 32;

// One timestamped parameter change. rampFrames > 0 makes it a ramp from the
// parameter's value when the event is reached to value, rampFrames later.
struct ParameterEvent
{
  uint32_t sampleOffset = 0;
  uint32_t index = 0;
  double value = 0.0;
  uint32_t rampFrames = 0;
};

// Helper to check if a plugin wants its blocks split at parameter changes
template <Plugin T>
constexpr bool sampleAccurateAutomation()
{
  if constexpr (requires {
                  { T::sampleAccurateAutomation() } -> std::convertible_to<bool>;
                })
  {
    return T::sampleAccurateAutomation();
  }
  return false;
}

// Advance a transport snapshot by a number of frames. Used to give each part
// of a split block the transport at its own first sample. Positions only move
// while the transport is playing; loop wrap-around is not followed.
inline TransportInfo advanceTransport(const TransportInfo& transport, uint32_t frames, double sampleRate) noexcept
{
  TransportInfo advanced = transport;
  if (!transport.isPlaying || frames == 0 || !(sampleRate > 0.0))
  {
    return advanced;
  }

  if (advanced.positionSamples)
  {
    *advanced.positionSamples += static_cast<int64_t>(frames);
  }
  if (advanced.positionSeconds)
  {
    *advanced.positionSeconds += frames / sampleRate;
  }
  if (advanced.positionBeats)
  {
    if (const auto samplesPerBeat = transport.samplesPerBeat(sampleRate))
    {
      *advanced.positionBeats += frames / *samplesPerBeat;

      // Keep the bar start pointing at the bar the new position is in
      if (advanced.barStartBeats && advanced.timeSignature)
      {
        const double barLength = advanced.timeSignature->quarterNotesPerBar();
        if (barLength > 0.0)
        {
          while (*advanced.positionBeats >= *advanced.barStartBeats + barLength)
          {
            *advanced.barStartBeats += barLength;
          }
        }
      }
    }
  }
  return advanced;
}

// Collects one block's timestamped parameter changes and processes the plugin
// with them. All storage is allocated by the constructor; everything else is
// real-time safe. Every member is called on the audio thread (or, outside
// processing, the thread that owns processing), never concurrently.
template <Plugin PluginType>
class AutomationProcessor
{
public:
  // Changes held per block; any beyond this are applied at the start of the block
  static constexpr std::size_t kEventCapacity = std::max<std::size_t>(1024, PluginType::parameterCount() * 16);

  // MIDI events per part of a split block, in and out
  static constexpr std::size_t kMidiCapacity = 4096;

  explicit AutomationProcessor(PluginType& plugin)
    : mPlugin(plugin)
  {
    mEvents.reserve(kEventCapacity);
    mRamps.resize(PluginType::parameterCount());
    mActiveRamps.reserve(PluginType::parameterCount());

    if constexpr (sampleAccurateAutomation<PluginType>())
    {
      mSegmentMidi.reserve(kMidiCapacity);
      if constexpr (generatesMidi<PluginType>())
      {
        mMidiOutput.reserve(kMidiCapacity);
      }
    }
  }

  AutomationProcessor(const AutomationProcessor&) = delete;
  AutomationProcessor& operator=(const AutomationProcessor&) = delete;

  void setSampleRate(double sampleRate) noexcept { mSampleRate = sampleRate; }

  // Queue a parameter change at a sample offset into the coming block. Changes
  // are kept in time order; changes at the same offset keep the order they were
  // added in. When the queue is full the change is applied straight away.
  void addEvent(ParameterEvent event) noexcept
  {
    if (event.index >= PluginType::parameterCount())
    {
      return;
    }

    if (mEvents.size() >= kEventCapacity)
    {
      applyEvent(event);
      return;
    }

    // Insert after any event at the same or an earlier offset. Hosts deliver
    // changes in time order (or nearly so, for VST3's per-parameter queues), so
    // this rarely moves anything.
    auto position = mEvents.end();
    while (position != mEvents.begin() && (position - 1)->sampleOffset > event.sampleOffset)
    {
      --position;
    }
    mEvents.insert(position, event);
  }

  void addEvent(uint32_t sampleOffset, std::size_t index, double value, uint32_t rampFrames = 0) noexcept { addEvent(ParameterEvent{sampleOffset, static_cast<uint32_t>(index), value, rampFrames}); }

  // Queue the transport snapshot for the coming block. Each part of a split
  // block gets it advanced to its own first sample.
  void setTransport(const TransportInfo& transport) noexcept
  {
    mTransport = transport;
    mHasTransport = true;
  }

  std::span<const ParameterEvent> pendingEvents() const noexcept { return mEvents; }

  // Apply every queued change now, without processing audio. For blocks a
  // wrapper does not process (zero frames, bypass). Ramps start but do not move.
  void applyPendingEvents() noexcept
  {
    for (const auto& event : mEvents)
    {
      applyEvent(event);
    }
    mEvents.clear();
    mHasTransport = false;
  }

  // Forget queued changes and any ramp in progress (plugin reset).
  void clear() noexcept
  {
    mEvents.clear();
    for (const auto index : mActiveRamps)
    {
      mRamps[index].active = false;
    }
    mActiveRamps.clear();
    mHasTransport = false;
  }

  bool isRamping() const noexcept { return !mActiveRamps.empty(); }

  // Process one block, applying the queued changes and transport, then clear
  // them. midiEvents must have their offsets relative to the start of the block.
  template <typename Sample>
  void process(AudioInputs<Sample> inputs, AudioOutputs<Sample> outputs, MidiEventsView midiEvents = {}) noexcept
  {
    const auto frameCount = static_cast<uint32_t>(outputs.getNumFrames() > 0 ? outputs.getNumFrames() : inputs.getNumFrames());
    mSplit = false;

    if constexpr (sampleAccurateAutomation<PluginType>())
    {
      if (!mEvents.empty() || !mActiveRamps.empty())
      {
        processSplit(inputs, outputs, midiEvents, frameCount);
        mEvents.clear();
        mHasTransport = false;
        return;
      }
    }

    // One call for the whole block: ramps take the value they reach by its
    // end. Changes are still taken in time order, so a ramp that starts or
    // ends partway through the block advances only by the frames after it.
    uint32_t position = 0;
    for (const auto& event : mEvents)
    {
      const auto offset = std::min(event.sampleOffset, frameCount);
      if (offset > position)
      {
        advanceRamps(offset - position);
        updateRamps();
        position = offset;
      }
      applyEvent(event);
    }
    mEvents.clear();
    advanceRamps(frameCount - position);
    updateRamps();

    if (mHasTransport)
    {
      if constexpr (receivesTransport<PluginType>())
      {
        mPlugin.setTransport(mTransport);
      }
    }

    callProcess(inputs, outputs, midiEvents);
    mHasTransport = false;
  }

  // The MIDI the plugin generated in the last process() call, with offsets
  // relative to the start of the whole block.
  MidiEventsView midiOutput() const noexcept
    requires(generatesMidi<PluginType>())
  {
    if (mSplit)
    {
      return mMidiOutput;
    }
    return mPlugin.midiOutput();
  }

private:
  struct Ramp
  {
    bool active = false;
    bool stepped = false;  // Holds startValue, then jumps to endValue at the end
    double startValue = 0.0;
    double endValue = 0.0;
    uint32_t totalFrames = 0;
    uint32_t elapsedFrames = 0;
  };

  void applyEvent(const ParameterEvent& event) noexcept
  {
    const auto index = static_cast<std::size_t>(event.index);
    stopRamp(index);

    if (event.rampFrames == 0)
    {
      mPlugin.setParameterValue(index, event.value);
      return;
    }

    auto& ramp = mRamps[index];
    ramp.active = true;
    ramp.stepped = PluginType::parameterInfo(index).isStepped();
    ramp.startValue = mPlugin.getParameterValue(index);
    ramp.endValue = event.value;
    ramp.totalFrames = event.rampFrames;
    ramp.elapsedFrames = 0;
    mActiveRamps.push_back(event.index);
  }

  void stopRamp(std::size_t index) noexcept
  {
    if (!mRamps[index].active)
    {
      return;
    }
    mRamps[index].active = false;
    mActiveRamps.erase(std::find(mActiveRamps.begin(), mActiveRamps.end(), static_cast<uint32_t>(index)));
  }

  // Set every ramping parameter to its value at the current position, and end
  // ramps that have reached their target.
  void updateRamps() noexcept
  {
    for (std::size_t i = 0; i < mActiveRamps.size();)
    {
      const auto index = static_cast<std::size_t>(mActiveRamps[i]);
      auto& ramp = mRamps[index];
      if (ramp.elapsedFrames >= ramp.totalFrames)
      {
        mPlugin.setParameterValue(index, ramp.endValue);
        ramp.active = false;
        mActiveRamps.erase(mActiveRamps.begin() + static_cast<std::ptrdiff_t>(i));
        continue;
      }
      if (ramp.stepped)
      {
        ++i;
        continue;
      }
      const double fraction = static_cast<double>(ramp.elapsedFrames) / static_cast<double>(ramp.totalFrames);
      mPlugin.setParameterValue(index, ramp.startValue + (ramp.endValue - ramp.startValue) * fraction);
      ++i;
    }
  }

  void advanceRamps(uint32_t frames) noexcept
  {
    for (const auto index : mActiveRamps)
    {
      auto& ramp = mRamps[index];
      ramp.elapsedFrames = std::min(ramp.totalFrames, ramp.elapsedFrames + frames);
    }
  }

  // Frames until the next ramp step or ramp end, from the current position.
  // A stepped ramp has no steps before its end.
  uint32_t framesToNextRampStep() const noexcept
  {
    uint32_t frames = UINT32_MAX;
    for (const auto index : mActiveRamps)
    {
      const auto& ramp = mRamps[index];
      const auto remaining = ramp.totalFrames - ramp.elapsedFrames;
      frames = std::min(frames, ramp.stepped ? remaining : std::min(remaining, kParameterRampStepFrames));
    }
    return std::max<uint32_t>(frames, 1);
  }

  template <typename Sample>
  void callProcess(AudioInputs<Sample> inputs, AudioOutputs<Sample> outputs, MidiEventsView midiEvents) noexcept
  {
    if constexpr (hasMidiProcess<PluginType>())
    {
      mPlugin.process(inputs, outputs, midiEvents);
    }
    else
    {
      (void)midiEvents;
      mPlugin.process(inputs, outputs);
    }
  }

  template <typename Sample>
  void processSplit(AudioInputs<Sample> inputs, AudioOutputs<Sample> outputs, MidiEventsView midiEvents, uint32_t frameCount) noexcept
  {
    mSplit = true;
    if constexpr (generatesMidi<PluginType>())
    {
      mMidiOutput.clear();
    }

    std::size_t nextEvent = 0;
    uint32_t position = 0;

    // A zero-length block still applies its changes
    if (frameCount == 0)
    {
      for (const auto& event : mEvents)
      {
        applyEvent(event);
      }
      return;
    }

    // Changes timestamped past the end of the block apply at its last frame.
    // Clamping keeps the queue in time order.
    const auto offsetOf = [frameCount](const ParameterEvent& event) { return std::min(event.sampleOffset, frameCount - 1); };

    while (position < frameCount)
    {
      // Bring ramps up to this point (ending any that are complete), then
      // apply the changes that fall at it
      updateRamps();
      while (nextEvent < mEvents.size() && offsetOf(mEvents[nextEvent]) <= position)
      {
        applyEvent(mEvents[nextEvent]);
        ++nextEvent;
      }

      // This part runs to the next change, ramp step or the end of the block
      uint32_t end = frameCount;
      if (nextEvent < mEvents.size())
      {
        end = std::min(end, offsetOf(mEvents[nextEvent]));
      }
      if (!mActiveRamps.empty())
      {
        end = std::min(end, position + framesToNextRampStep());
      }
      const bool lastPart = end >= frameCount;

      const auto range = choc::buffer::FrameRange{position, end};

      if (mHasTransport)
      {
        if constexpr (receivesTransport<PluginType>())
        {
          mPlugin.setTransport(advanceTransport(mTransport, position, mSampleRate));
        }
      }

      // MIDI for this part, with offsets moved to its start. The first part
      // also takes early events, the last part late ones.
      mSegmentMidi.clear();
      if constexpr (hasMidiProcess<PluginType>())
      {
        for (const auto& event : midiEvents)
        {
          const bool inPart = (event.sampleOffset >= static_cast<int32_t>(position) || position == 0) && (event.sampleOffset < static_cast<int32_t>(end) || lastPart);
          if (inPart && mSegmentMidi.size() < mSegmentMidi.capacity())
          {
            auto shifted = event;
            shifted.sampleOffset = std::max<int32_t>(0, event.sampleOffset - static_cast<int32_t>(position));
            mSegmentMidi.push_back(shifted);
          }
        }
      }

      callProcess(AudioInputs<Sample>{inputs.getFrameRange(range)}, AudioOutputs<Sample>{outputs.getFrameRange(range)}, MidiEventsView{mSegmentMidi});

      if constexpr (generatesMidi<PluginType>())
      {
        for (const auto& event : mPlugin.midiOutput())
        {
          if (mMidiOutput.size() >= mMidiOutput.capacity())
          {
            break;
          }
          auto shifted = event;
          shifted.sampleOffset += static_cast<int32_t>(position);
          mMidiOutput.push_back(shifted);
        }
      }

      advanceRamps(end - position);
      position = end;
    }
  }

  PluginType& mPlugin;
  double mSampleRate = 44100.0;

  std::vector<ParameterEvent> mEvents;
  std::vector<Ramp> mRamps;           // Indexed by parameter
  std::vector<uint32_t> mActiveRamps; // Parameters with a ramp in progress

  TransportInfo mTransport;
  bool mHasTransport = false;

  bool mSplit = false;                 // The last block was processed in parts
  std::vector<MidiEvent> mSegmentMidi; // MIDI input for one part
  std::vector<MidiEvent> mMidiOutput;  // MIDI output of all parts
};

} // namespace mplug
