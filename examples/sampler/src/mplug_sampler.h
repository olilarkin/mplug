#pragma once

#include <mplug/mplug.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Forward declaration for sfizz
namespace sfz
{
class Sfizz;
}

// ============================================================================
// MPlug Sampler Plugin
// ============================================================================

/// A sampler instrument using the sfizz library for SFZ file playback.
/// Supports loading SFZ instruments and rendering polyphonic sample-based audio.
class MPlugSampler
{
public:
  MPlugSampler();
  ~MPlugSampler();

  // Non-copyable, non-movable due to sfizz ownership
  MPlugSampler(const MPlugSampler&) = delete;
  MPlugSampler& operator=(const MPlugSampler&) = delete;
  MPlugSampler(MPlugSampler&&) = delete;
  MPlugSampler& operator=(MPlugSampler&&) = delete;

  // Plugin metadata
  static constexpr std::string_view name() { return "MPlug Sampler"; }
  static constexpr bool processesMidi() { return true; }
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {"Output", 2}; }
  static constexpr std::size_t parameterCount() { return 4; }

  static constexpr mplug::ParameterInfo parameterInfo(std::size_t index)
  {
    using namespace mplug;

    switch (index)
    {
      case 0:
        return ParameterInfo{.name = "Master Volume",
                             .shortName = "Vol",
                             .minValue = -60.0,
                             .maxValue = 12.0,
                             .defaultValue = 0.0,
                             .flags = ParameterFlags::Automatable,
                             .unit = ParameterUnit::Decibels};
      case 1:
        return ParameterInfo{.name = "Voices",
                             .shortName = "Voices",
                             .minValue = 1.0,
                             .maxValue = 128.0,
                             .defaultValue = 64.0,
                             .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
                             .unit = ParameterUnit::Generic};
      case 2:
        return ParameterInfo{.name = "Sample Quality",
                             .shortName = "Quality",
                             .minValue = 0.0,
                             .maxValue = 10.0,
                             .defaultValue = 2.0,
                             .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
                             .unit = ParameterUnit::Generic};
      case 3:
        return ParameterInfo{.name = "Pitch Bend Range",
                             .shortName = "PB Range",
                             .minValue = 1.0,
                             .maxValue = 24.0,
                             .defaultValue = 2.0,
                             .flags = ParameterFlags::Automatable | ParameterFlags::Stepped,
                             .unit = ParameterUnit::Semitones};
      default:
        return ParameterInfo{};
    }
  }

  // Lifecycle
  void prepare(double sampleRate, int maxBlockSize);
  void reset();

  // Processing with MIDI
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs, mplug::MidiEventsView midiEvents) noexcept;

  // Non-MIDI process for compatibility
  void process(mplug::AudioInputsView inputs, mplug::AudioOutputsView outputs) noexcept
  {
    process(inputs, outputs, mplug::MidiEventsView{});
  }

  // Parameters
  double getParameterValue(std::size_t index) const;
  void setParameterValue(std::size_t index, double value);

  // SFZ file loading (control thread only)
  bool loadSfzFile(const std::string& path);
  bool loadSfzString(const std::string& virtualPath, const std::string& sfzContent);

  // Query state
  int getNumActiveVoices() const;
  int getNumRegions() const;
  bool isInstrumentLoaded() const;

private:
  std::unique_ptr<sfz::Sfizz> mSfizz;

  // Audio rendering buffers (non-interleaved stereo)
  std::vector<float> mLeftBuffer;
  std::vector<float> mRightBuffer;
  std::array<float*, 2> mBufferPtrs{};

  // Parameters (atomic for thread safety)
  std::atomic<double> mMasterVolume{0.0};
  std::atomic<double> mVoices{64.0};
  std::atomic<double> mSampleQuality{2.0};
  std::atomic<double> mPitchBendRange{2.0};

  // State
  double mSampleRate{48000.0};
  int mMaxBlockSize{1024};
  std::atomic<bool> mInstrumentLoaded{false};

  // Mutex for sfizz control operations (loading files, etc.)
  mutable std::mutex mControlMutex;

  void updateSfizzParameters();
};

static_assert(mplug::Plugin<MPlugSampler>, "MPlugSampler must satisfy the Plugin concept");
