#pragma once

#include <mplug/mplug_plugin.h>
#include <mplug/mplug_rtsan.h>

#include <choc/audio/choc_AudioFileFormat.h>
#include <choc/audio/choc_AudioFileFormat_WAV.h>
#include <choc/audio/choc_MIDI.h>
#include <choc/audio/choc_MIDIFile.h>
#include <choc/audio/choc_MIDISequence.h>
#include <choc/audio/io/choc_AudioMIDIPlayer.h>
#include <choc/containers/choc_ArgumentList.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#ifdef __APPLE__
#include <mach/mach_time.h>
#endif

namespace mplug::cli
{

// Concept to detect if a plugin has setWclapPath method
template<typename T>
concept HasSetWclapPath = requires(T& t, const std::string& path)
{
  { t.setWclapPath(path) } -> std::convertible_to<bool>;
};

template<Plugin PluginType>
class CliAdapter : public choc::audio::io::AudioMIDICallback
{
  using Sample = SampleTypeOf<PluginType>;

public:
  struct Options
  {
    double sampleRate = 48000.0;
    int blockSize = 512;
    std::vector<std::pair<std::size_t, double>> initialParameters;
    std::string wclapPath;
    std::string midiFile;  // MIDI file for realtime playback
    int benchmarkIterations = 100000;
    int benchmarkWarmup = 1000;
    std::string benchmarkSignal = "noise";  // "noise", "silence", "impulse"
    bool benchmarkJson = false;
  };

  explicit CliAdapter(const Options& options = {})
    : mOptions(options)
  {
    MPLUG_RTSAN_INIT();
  }

  ~CliAdapter()
  {
    stopRealtime();
  }

  // Initialize plugin (apply wclap path and initial parameters)
  int initialize()
  {
    // Load WCLAP if specified and plugin supports it
    if constexpr (HasSetWclapPath<PluginType>)
    {
      if (!mOptions.wclapPath.empty())
      {
        if (!mPlugin.setWclapPath(mOptions.wclapPath))
        {
          std::cerr << "Error: Failed to load WCLAP: " << mOptions.wclapPath << "\n";
          return 1;
        }
      }
    }

    // Apply initial parameters
    for (const auto& [index, value] : mOptions.initialParameters)
    {
      if (index < PluginType::parameterCount())
      {
        mPlugin.setParameterValue(index, value);
      }
    }

    return 0;
  }

  int showInfo() const
  {
    std::cout << "Plugin: " << PluginType::name() << "\n\n";

    std::cout << "Input buses: " << PluginType::inputBusCount() << "\n";
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      auto info = PluginType::inputBusInfo(i);
      std::cout << "  [" << i << "] " << info.name << " (" << info.channelCount << " ch)\n";
    }

    std::cout << "\nOutput buses: " << PluginType::outputBusCount() << "\n";
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      auto info = PluginType::outputBusInfo(i);
      std::cout << "  [" << i << "] " << info.name << " (" << info.channelCount << " ch)\n";
    }

    std::cout << "\nParameters: " << PluginType::parameterCount() << "\n";
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      auto info = PluginType::parameterInfo(i);
      std::cout << "  [" << i << "] " << info.name << " = " << mPlugin.getParameterValue(i)
                << " (range: " << info.minValue << " - " << info.maxValue << ", default: " << info.defaultValue << ")\n";
    }

    return 0;
  }

  int listParameters() const
  {
    for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
    {
      auto info = PluginType::parameterInfo(i);
      std::cout << "[" << i << "] " << info.name << "\n";
      std::cout << "    Value:   " << mPlugin.getParameterValue(i) << "\n";
      std::cout << "    Range:   " << info.minValue << " - " << info.maxValue << "\n";
      std::cout << "    Default: " << info.defaultValue << "\n";
      std::cout << "    Unit:    " << unitToString(info.unit) << "\n";
    }
    return 0;
  }

  int listBuses() const
  {
    std::cout << "Input buses:\n";
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      auto info = PluginType::inputBusInfo(i);
      std::cout << "  [" << i << "] " << info.name << " - " << info.channelCount << " channels\n";
    }

    std::cout << "Output buses:\n";
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      auto info = PluginType::outputBusInfo(i);
      std::cout << "  [" << i << "] " << info.name << " - " << info.channelCount << " channels\n";
    }
    return 0;
  }

  int getParameter(std::size_t index) const
  {
    if (index >= PluginType::parameterCount())
    {
      std::cerr << "Error: Parameter index " << index << " out of range (0-" << (PluginType::parameterCount() - 1) << ")\n";
      return 1;
    }

    auto info = PluginType::parameterInfo(index);
    std::cout << info.name << " = " << mPlugin.getParameterValue(index) << "\n";
    return 0;
  }

  int setParameter(std::size_t index, double value)
  {
    if (index >= PluginType::parameterCount())
    {
      std::cerr << "Error: Parameter index " << index << " out of range (0-" << (PluginType::parameterCount() - 1) << ")\n";
      return 1;
    }

    mPlugin.setParameterValue(index, value);
    auto info = PluginType::parameterInfo(index);
    std::cout << info.name << " = " << mPlugin.getParameterValue(index) << "\n";
    return 0;
  }

  // Value accessors for MCP tools
  double getParameterValue(std::size_t index) const
  {
    return mPlugin.getParameterValue(index);
  }

  void setParameterValue(std::size_t index, double value)
  {
    mPlugin.setParameterValue(index, value);
  }

  bool loadWclap(const std::string& path)
  {
    if constexpr (HasSetWclapPath<PluginType>)
    {
      return mPlugin.setWclapPath(path);
    }
    else
    {
      (void)path;
      return false;
    }
  }

  // Static forwarding methods for MCP tools (lambdas can't access template params directly)
  static constexpr std::string_view name() { return PluginType::name(); }
  static constexpr std::size_t inputBusCount() { return PluginType::inputBusCount(); }
  static constexpr BusInfo inputBusInfo(std::size_t i) { return PluginType::inputBusInfo(i); }
  static constexpr std::size_t outputBusCount() { return PluginType::outputBusCount(); }
  static constexpr BusInfo outputBusInfo(std::size_t i) { return PluginType::outputBusInfo(i); }
  static constexpr std::size_t parameterCount() { return PluginType::parameterCount(); }
  static constexpr ParameterInfo parameterInfo(std::size_t i) { return PluginType::parameterInfo(i); }
  static constexpr bool hasWclapSupport() { return HasSetWclapPath<PluginType>; }

  int processFile(const std::string& inputPath, const std::string& outputPath)
  {
    // Load input file
    choc::audio::WAVAudioFileFormat<false> wavReader;
    auto inputStream = std::make_shared<std::ifstream>(inputPath, std::ios::binary);

    if (!inputStream->is_open())
    {
      std::cerr << "Error: Cannot open input file: " << inputPath << "\n";
      return 1;
    }

    auto reader = wavReader.createReader(inputStream);
    if (!reader)
    {
      std::cerr << "Error: Cannot read WAV file: " << inputPath << "\n";
      return 1;
    }

    auto& props = reader->getProperties();
    std::cout << "Input: " << inputPath << "\n";
    std::cout << "  Sample rate: " << props.sampleRate << " Hz\n";
    std::cout << "  Channels: " << props.numChannels << "\n";
    std::cout << "  Frames: " << props.numFrames << "\n";

    // Load entire file into memory
    auto inputData = reader->loadFileContent(0);  // 0 = no resampling

    // Calculate plugin channel counts
    std::size_t pluginInputChannels = 0;
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      pluginInputChannels += PluginType::inputBusInfo(i).channelCount;
    }

    std::size_t pluginOutputChannels = 0;
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      pluginOutputChannels += PluginType::outputBusInfo(i).channelCount;
    }

    const auto numFrames = inputData.frames.getNumFrames();
    const auto fileChannels = inputData.frames.getNumChannels();

    // Prepare plugin
    mPlugin.prepare(inputData.sampleRate, mOptions.blockSize);

    // Allocate processing buffers (using Sample type for plugin's precision)
    choc::buffer::ChannelArrayBuffer<Sample> inputBuffer(static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
                                                         static_cast<choc::buffer::FrameCount>(mOptions.blockSize));
    choc::buffer::ChannelArrayBuffer<Sample> outputBuffer(static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
                                                          static_cast<choc::buffer::FrameCount>(mOptions.blockSize));

    // Allocate output file buffer (float for WAV I/O)
    choc::buffer::ChannelArrayBuffer<float> outputFileBuffer(static_cast<choc::buffer::ChannelCount>(pluginOutputChannels), numFrames);

    // Process in blocks
    const auto blockSize = static_cast<choc::buffer::FrameCount>(mOptions.blockSize);
    choc::buffer::FrameCount frameIndex = 0;

    while (frameIndex < numFrames)
    {
      const auto framesToProcess = std::min(blockSize, numFrames - frameIndex);

      // Clear input buffer
      inputBuffer.clear();

      // Copy input data (float from file → Sample for plugin)
      for (choc::buffer::ChannelCount ch = 0; ch < std::min(fileChannels, static_cast<choc::buffer::ChannelCount>(pluginInputChannels)); ++ch)
      {
        for (choc::buffer::FrameCount f = 0; f < framesToProcess; ++f)
        {
          inputBuffer.getSample(ch, f) = static_cast<Sample>(inputData.frames.getSample(ch, frameIndex + f));
        }
      }

      // Clear output buffer
      outputBuffer.clear();

      // Create views for the actual frames to process
      auto inputView = inputBuffer.getFrameRange({0, framesToProcess});
      auto outputView = outputBuffer.getFrameRange({0, framesToProcess});

      // Process
      mPlugin.process(inputView, outputView);

      // Copy output to file buffer (Sample → float for WAV)
      for (choc::buffer::ChannelCount ch = 0; ch < static_cast<choc::buffer::ChannelCount>(pluginOutputChannels); ++ch)
      {
        for (choc::buffer::FrameCount f = 0; f < framesToProcess; ++f)
        {
          outputFileBuffer.getSample(ch, frameIndex + f) = static_cast<float>(outputBuffer.getSample(ch, f));
        }
      }

      frameIndex += framesToProcess;
    }

    // Reset plugin
    mPlugin.reset();

    // Write output file
    choc::audio::WAVAudioFileFormat<true> wavWriter;

    choc::audio::AudioFileProperties outProps;
    outProps.sampleRate = inputData.sampleRate;
    outProps.numChannels = static_cast<uint32_t>(pluginOutputChannels);
    outProps.bitDepth = choc::audio::BitDepth::int16;

    auto outputStream = std::make_shared<std::fstream>(outputPath, std::ios::binary | std::ios::out | std::ios::trunc);
    if (!outputStream->is_open())
    {
      std::cerr << "Error: Cannot create output file: " << outputPath << "\n";
      return 1;
    }

    auto writer = wavWriter.createWriter(outputStream, outProps);
    if (!writer)
    {
      std::cerr << "Error: Cannot create WAV writer for: " << outputPath << "\n";
      return 1;
    }

    if (!writer->appendFrames(outputFileBuffer.getView()))
    {
      std::cerr << "Error: Failed to write audio data\n";
      return 1;
    }

    std::cout << "Output: " << outputPath << "\n";
    std::cout << "  Sample rate: " << inputData.sampleRate << " Hz\n";
    std::cout << "  Channels: " << pluginOutputChannels << "\n";
    std::cout << "  Frames: " << numFrames << "\n";
    std::cout << "  Duration: " << (static_cast<double>(numFrames) / inputData.sampleRate) << " seconds\n";

    return 0;
  }

  // Run in realtime mode with audio device
  int runRealtime(choc::audio::io::AudioMIDIPlayer& audioPlayer)
  {
    mAudioPlayer = &audioPlayer;

    auto error = audioPlayer.getLastError();
    if (!error.empty())
    {
      std::cerr << "Error: " << error << "\n";
      return 1;
    }

    // Load MIDI file if specified
    if (!mOptions.midiFile.empty())
    {
      if (!loadMidiFile(mOptions.midiFile))
      {
        std::cerr << "Error: Failed to load MIDI file: " << mOptions.midiFile << "\n";
        return 1;
      }
      std::cout << "Loaded MIDI file: " << mOptions.midiFile << "\n";
      std::cout << "  Events: " << mMidiSequence.events.size() << "\n";
      if (!mMidiSequence.events.empty())
      {
        std::cout << "  Duration: " << mMidiSequence.events.back().timeStamp << " seconds\n";
      }
    }

    // Allocate buffers
    const auto maxFrameCount = audioPlayer.options.blockSize > 0 ? audioPlayer.options.blockSize : 512;
    mSilenceBuffer.resize(maxFrameCount, 0.0f);
    mDiscardBuffer.resize(maxFrameCount, 0.0f);

    const auto maxInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto maxOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());
    mInputChannelPointers.resize(maxInputChannels);
    mOutputChannelPointers.resize(maxOutputChannels);

    // Prepare plugin
    const auto sampleRate = audioPlayer.options.sampleRate > 0 ? audioPlayer.options.sampleRate : 48000;
    mPlugin.prepare(static_cast<double>(sampleRate), static_cast<int>(maxFrameCount));
    mSampleRate = static_cast<double>(sampleRate);

    // Attach callback and start
    audioPlayer.addCallback(*this);
    mRunning.store(true);
    mStartTime = std::chrono::steady_clock::now();

    std::cout << "Running " << PluginType::name() << " (realtime mode)\n";
    std::cout << "  Sample rate: " << sampleRate << " Hz\n";
    std::cout << "  Block size: " << maxFrameCount << "\n";
    std::cout << "Press Ctrl+C to stop, or type 'quit' and press Enter.\n\n";

    // Start MIDI playback position at 0
    if (!mMidiSequence.events.empty() && mMidiIterator)
    {
      mMidiIterator->setTime(0.0);
    }

    // Interactive input while running
    std::string line;
    while (mRunning.load())
    {
      std::cout << "> ";
      std::cout.flush();

      if (!std::getline(std::cin, line))
      {
        break;
      }

      if (!processRealtimeCommand(line))
      {
        break;
      }
    }

    // Cleanup
    audioPlayer.removeCallback(*this);
    mPlugin.reset();
    mAudioPlayer = nullptr;

    return 0;
  }

  void stopRealtime()
  {
    mRunning.store(false);
  }

  int runInteractive()
  {
    std::cout << "MPlug CLI - " << PluginType::name() << "\n";
    std::cout << "Type 'help' for commands, 'quit' to exit.\n\n";

    // Prepare plugin for interactive use
    mPlugin.prepare(mOptions.sampleRate, mOptions.blockSize);

    std::string line;
    while (true)
    {
      std::cout << "> ";
      std::cout.flush();

      if (!std::getline(std::cin, line))
      {
        break;
      }

      if (!processCommand(line))
      {
        break;  // quit command
      }
    }

    mPlugin.reset();
    return 0;
  }

  int runBenchmark()
  {
    const auto sampleRate = mOptions.sampleRate;
    const auto blockSize = mOptions.blockSize;

    // Calculate plugin channel counts
    std::size_t pluginInputChannels = 0;
    for (std::size_t i = 0; i < PluginType::inputBusCount(); ++i)
    {
      pluginInputChannels += PluginType::inputBusInfo(i).channelCount;
    }

    std::size_t pluginOutputChannels = 0;
    for (std::size_t i = 0; i < PluginType::outputBusCount(); ++i)
    {
      pluginOutputChannels += PluginType::outputBusInfo(i).channelCount;
    }

    // Allocate buffers (using Sample type for plugin's precision)
    choc::buffer::ChannelArrayBuffer<Sample> sourceBuffer(static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
                                                           static_cast<choc::buffer::FrameCount>(blockSize));
    choc::buffer::ChannelArrayBuffer<Sample> inputBuffer(static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
                                                          static_cast<choc::buffer::FrameCount>(blockSize));
    choc::buffer::ChannelArrayBuffer<Sample> outputBuffer(static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
                                                           static_cast<choc::buffer::FrameCount>(blockSize));

    // Generate signal into source buffer
    generateSignal(sourceBuffer);

    // Prepare plugin
    mPlugin.prepare(sampleRate, blockSize);

    // Warmup
    for (int i = 0; i < mOptions.benchmarkWarmup; ++i)
    {
      choc::buffer::copy(inputBuffer, sourceBuffer);
      outputBuffer.clear();
      mPlugin.process(inputBuffer.getView(), outputBuffer.getView());
    }

    // Timed loop
    std::vector<double> timingsUs(static_cast<std::size_t>(mOptions.benchmarkIterations));
    for (int i = 0; i < mOptions.benchmarkIterations; ++i)
    {
      choc::buffer::copy(inputBuffer, sourceBuffer);
      outputBuffer.clear();

      auto start = highResolutionNow();
      mPlugin.process(inputBuffer.getView(), outputBuffer.getView());
      auto end = highResolutionNow();

      timingsUs[static_cast<std::size_t>(i)] = highResolutionDurationUs(start, end);
    }

    mPlugin.reset();

    reportBenchmarkResults(timingsUs, pluginInputChannels, pluginOutputChannels);
    return 0;
  }

  // AudioMIDICallback implementation
  void sampleRateChanged(double newRate) override
  {
    mSampleRate = newRate;
    const auto maxFrameCount = mAudioPlayer ? mAudioPlayer->options.blockSize : 512;
    mPlugin.prepare(newRate, static_cast<int>(maxFrameCount));
  }

  void startBlock() override
  {
    // Get current playback time for MIDI scheduling
    auto now = std::chrono::steady_clock::now();
    mCurrentTime = std::chrono::duration<double>(now - mStartTime).count();
  }

  void processSubBlock(const choc::audio::AudioMIDIBlockDispatcher::Block& block, bool replaceOutput) override
  {
    MPLUG_RTSAN_SCOPED_REALTIME();

    const auto frameCount = block.audioOutput.getNumFrames();

    // Calculate block duration in seconds
    double blockDuration = static_cast<double>(frameCount) / mSampleRate;

    // Process MIDI events from file
    if (!mMidiSequence.events.empty() && mMidiIterator)
    {
      auto events = mMidiIterator->readNextEvents(blockDuration);

      for (const auto& event : events)
      {
        handleMidiMessage(event.message);
      }
    }

    // Process pending note events (from interactive commands)
    processNoteQueue();

    const auto inputChannels = std::min(
        static_cast<std::size_t>(block.audioInput.getNumChannels()),
        static_cast<std::size_t>(totalInputChannels<PluginType>()));
    const auto outputChannels = std::min(
        static_cast<std::size_t>(block.audioOutput.getNumChannels()),
        static_cast<std::size_t>(totalOutputChannels<PluginType>()));
    const auto pluginInputChannels = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto pluginOutputChannels = static_cast<std::size_t>(totalOutputChannels<PluginType>());

    if constexpr (std::is_same_v<Sample, float>)
    {
      // Float plugin — zero-copy path
      for (std::size_t ch = 0; ch < inputChannels; ++ch)
        mInputChannelPointers[ch] = block.audioInput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
      for (std::size_t ch = inputChannels; ch < pluginInputChannels; ++ch)
        mInputChannelPointers[ch] = mSilenceBuffer.data();

      for (std::size_t ch = 0; ch < outputChannels; ++ch)
        mOutputChannelPointers[ch] = block.audioOutput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
      for (std::size_t ch = outputChannels; ch < pluginOutputChannels; ++ch)
        mOutputChannelPointers[ch] = mDiscardBuffer.data();

      auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const float* const*>(mInputChannelPointers.data()),
          static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
          frameCount);

      auto outputView = choc::buffer::createChannelArrayView(
          mOutputChannelPointers.data(),
          static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
          frameCount);

      if (replaceOutput)
        outputView.clear();

      mPlugin.process(inputView, outputView);
    }
    else
    {
      // Double plugin — convert float→double, process, convert double→float
      const auto frames = static_cast<std::size_t>(frameCount);

      mConvInputBuffer.resize(pluginInputChannels * frames);
      mConvOutputBuffer.resize(pluginOutputChannels * frames);
      mConvInputPointers.resize(pluginInputChannels);
      mConvOutputPointers.resize(pluginOutputChannels);

      for (std::size_t ch = 0; ch < inputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        const auto* src = block.audioInput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
        for (std::size_t i = 0; i < frames; ++i)
          dst[i] = static_cast<Sample>(src[i]);
      }
      for (std::size_t ch = inputChannels; ch < pluginInputChannels; ++ch)
      {
        auto* dst = mConvInputBuffer.data() + ch * frames;
        mConvInputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      for (std::size_t ch = 0; ch < pluginOutputChannels; ++ch)
      {
        auto* dst = mConvOutputBuffer.data() + ch * frames;
        mConvOutputPointers[ch] = dst;
        std::fill_n(dst, frames, Sample{0});
      }

      auto inputView = choc::buffer::createChannelArrayView(
          const_cast<const Sample* const*>(mConvInputPointers.data()),
          static_cast<choc::buffer::ChannelCount>(pluginInputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount));

      auto outputView = choc::buffer::createChannelArrayView(
          mConvOutputPointers.data(),
          static_cast<choc::buffer::ChannelCount>(pluginOutputChannels),
          static_cast<choc::buffer::FrameCount>(frameCount));

      mPlugin.process(inputView, outputView);

      // Convert double output back to float
      for (std::size_t ch = 0; ch < outputChannels; ++ch)
      {
        const auto* src = mConvOutputBuffer.data() + ch * frames;
        auto* out = block.audioOutput.getChannel(static_cast<choc::buffer::ChannelCount>(ch)).data.data;
        for (std::size_t i = 0; i < frames; ++i)
          out[i] = static_cast<float>(src[i]);
      }
    }
  }

  void endBlock() override
  {
  }

private:
  bool loadMidiFile(const std::string& path)
  {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
    {
      return false;
    }

    // Read entire file
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    try
    {
      choc::midi::File midiFile;
      midiFile.load(data.data(), data.size());
      mMidiSequence = midiFile.toSequence();
      mMidiIterator.emplace(mMidiSequence);
      return true;
    }
    catch (const std::exception& e)
    {
      std::cerr << "MIDI file error: " << e.what() << "\n";
      return false;
    }
  }

  void handleMidiMessage(const choc::midi::LongMessage& message)
  {
    if (message.isShortMessage())
    {
      if (message.isNoteOn())
      {
        triggerNoteOn(message.getChannel0to15(), message.getNoteNumber(), message.getVelocity());
      }
      else if (message.isNoteOff())
      {
        triggerNoteOff(message.getChannel0to15(), message.getNoteNumber());
      }
    }
  }

  void triggerNoteOn(int channel, int note, int velocity)
  {
    // If plugin has handleNoteOn method, use it
    if constexpr (requires { mPlugin.handleNoteOn(0, 0, 0.0f); })
    {
      mPlugin.handleNoteOn(channel, note, velocity / 127.0f);
    }
    // Otherwise, for synth plugins with Frequency and Gate parameters:
    else if constexpr (PluginType::parameterCount() >= 3)
    {
      double freq = 440.0 * std::pow(2.0, (note - 69) / 12.0);
      mPlugin.setParameterValue(0, freq);  // Frequency
      mPlugin.setParameterValue(2, 1.0);   // Gate on
    }

    mLastNoteOn = note;
  }

  void triggerNoteOff(int channel, int note)
  {
    // If plugin has handleNoteOff method, use it
    if constexpr (requires { mPlugin.handleNoteOff(0, 0); })
    {
      mPlugin.handleNoteOff(channel, note);
    }
    // Otherwise, only turn off if this is the last note played
    else if (note == mLastNoteOn)
    {
      if constexpr (PluginType::parameterCount() >= 3)
      {
        mPlugin.setParameterValue(2, 0.0);  // Gate off
      }
    }
  }

  struct NoteEvent
  {
    bool isNoteOn;
    int channel;
    int note;
    int velocity;
  };

  void processNoteQueue()
  {
    NoteEvent event;
    while (mNoteQueue.pop(event))
    {
      if (event.isNoteOn)
      {
        triggerNoteOn(event.channel, event.note, event.velocity);
      }
      else
      {
        triggerNoteOff(event.channel, event.note);
      }
    }
  }

  // Simple lock-free single-producer single-consumer queue for note events
  struct NoteQueue
  {
    static constexpr std::size_t kSize = 256;
    NoteEvent events[kSize];
    std::atomic<std::size_t> head{0};
    std::atomic<std::size_t> tail{0};

    bool push(const NoteEvent& event)
    {
      std::size_t currentTail = tail.load(std::memory_order_relaxed);
      std::size_t nextTail = (currentTail + 1) % kSize;

      if (nextTail == head.load(std::memory_order_acquire))
      {
        return false;  // Full
      }

      events[currentTail] = event;
      tail.store(nextTail, std::memory_order_release);
      return true;
    }

    bool pop(NoteEvent& event)
    {
      std::size_t currentHead = head.load(std::memory_order_relaxed);

      if (currentHead == tail.load(std::memory_order_acquire))
      {
        return false;  // Empty
      }

      event = events[currentHead];
      head.store((currentHead + 1) % kSize, std::memory_order_release);
      return true;
    }
  };

  bool processRealtimeCommand(const std::string& line)
  {
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    if (cmd.empty())
    {
      return true;
    }

    if (cmd == "quit" || cmd == "exit" || cmd == "q")
    {
      return false;
    }

    if (cmd == "help" || cmd == "?")
    {
      printRealtimeHelp();
    }
    else if (cmd == "note-on" || cmd == "on")
    {
      int note, velocity = 100;
      int channel = 0;

      if (iss >> note)
      {
        iss >> velocity;
        iss >> channel;

        mNoteQueue.push({true, channel, note, velocity});
        std::cout << "Note on: " << note << " vel=" << velocity << " ch=" << channel << "\n";
      }
      else
      {
        std::cerr << "Usage: note-on <note> [velocity=100] [channel=0]\n";
      }
    }
    else if (cmd == "note-off" || cmd == "off")
    {
      int note;
      int channel = 0;

      if (iss >> note)
      {
        iss >> channel;
        mNoteQueue.push({false, channel, note, 0});
        std::cout << "Note off: " << note << " ch=" << channel << "\n";
      }
      else
      {
        std::cerr << "Usage: note-off <note> [channel=0]\n";
      }
    }
    else if (cmd == "note")
    {
      // Play a note for a duration (ms)
      int note, velocity = 100, durationMs = 500;
      int channel = 0;

      if (iss >> note)
      {
        iss >> velocity >> durationMs >> channel;

        mNoteQueue.push({true, channel, note, velocity});
        std::cout << "Note: " << note << " vel=" << velocity << " dur=" << durationMs << "ms ch=" << channel << "\n";

        // Schedule note-off in a separate thread
        std::thread([this, note, channel, durationMs]()
        {
          std::this_thread::sleep_for(std::chrono::milliseconds(durationMs));
          mNoteQueue.push({false, channel, note, 0});
        }).detach();
      }
      else
      {
        std::cerr << "Usage: note <note> [velocity=100] [duration_ms=500] [channel=0]\n";
      }
    }
    else if (cmd == "midi")
    {
      // Load and play a new MIDI file
      std::string path;
      if (iss >> path)
      {
        if (loadMidiFile(path))
        {
          mStartTime = std::chrono::steady_clock::now();
          if (mMidiIterator)
          {
            mMidiIterator->setTime(0.0);
          }
          std::cout << "Loaded MIDI file: " << path << " (" << mMidiSequence.events.size() << " events)\n";
        }
        else
        {
          std::cerr << "Failed to load MIDI file: " << path << "\n";
        }
      }
      else
      {
        std::cerr << "Usage: midi <path>\n";
      }
    }
    else if (cmd == "seek")
    {
      // Seek to position in MIDI file
      double time;
      if (iss >> time)
      {
        if (mMidiIterator)
        {
          mMidiIterator->setTime(time);
        }
        auto offset = std::chrono::duration<double>(time);
        mStartTime = std::chrono::steady_clock::now() - std::chrono::duration_cast<std::chrono::steady_clock::duration>(offset);
        std::cout << "Seeked to " << time << " seconds\n";
      }
      else
      {
        std::cerr << "Usage: seek <time_seconds>\n";
      }
    }
    else if (cmd == "set")
    {
      std::size_t idx;
      double val;
      if (iss >> idx >> val)
      {
        if (idx < PluginType::parameterCount())
        {
          mPlugin.setParameterValue(idx, val);
          auto info = PluginType::parameterInfo(idx);
          std::cout << info.name << " = " << mPlugin.getParameterValue(idx) << "\n";
        }
        else
        {
          std::cerr << "Parameter index out of range\n";
        }
      }
      else
      {
        std::cerr << "Usage: set <index> <value>\n";
      }
    }
    else if (cmd == "get")
    {
      std::size_t idx;
      if (iss >> idx)
      {
        if (idx < PluginType::parameterCount())
        {
          auto info = PluginType::parameterInfo(idx);
          std::cout << info.name << " = " << mPlugin.getParameterValue(idx) << "\n";
        }
        else
        {
          std::cerr << "Parameter index out of range\n";
        }
      }
      else
      {
        std::cerr << "Usage: get <index>\n";
      }
    }
    else if (cmd == "list")
    {
      listParameters();
    }
    else if (cmd == "time")
    {
      std::cout << "Playback time: " << mCurrentTime << " seconds\n";
    }
    else
    {
      std::cerr << "Unknown command: " << cmd << ". Type 'help' for commands.\n";
    }

    return true;
  }

  void printRealtimeHelp() const
  {
    std::cout << "Realtime mode commands:\n";
    std::cout << "  note-on <n> [vel] [ch]   Trigger note on (vel=0-127, ch=0-15)\n";
    std::cout << "  note-off <n> [ch]        Trigger note off\n";
    std::cout << "  note <n> [v] [ms] [ch]   Play note for duration (ms)\n";
    std::cout << "  on <n> [v] [ch]          Shorthand for note-on\n";
    std::cout << "  off <n> [ch]             Shorthand for note-off\n";
    std::cout << "  midi <path>              Load and play MIDI file\n";
    std::cout << "  seek <seconds>           Seek to position in MIDI\n";
    std::cout << "  set <idx> <val>          Set parameter value\n";
    std::cout << "  get <idx>                Get parameter value\n";
    std::cout << "  list                     List all parameters\n";
    std::cout << "  time                     Show current playback time\n";
    std::cout << "  help                     Show this help\n";
    std::cout << "  quit                     Stop and exit\n";
  }

  bool processCommand(const std::string& line)
  {
    std::istringstream iss(line);
    std::string cmd;
    iss >> cmd;

    if (cmd.empty())
    {
      return true;
    }

    if (cmd == "quit" || cmd == "exit" || cmd == "q")
    {
      return false;
    }

    if (cmd == "help" || cmd == "?")
    {
      printHelp();
    }
    else if (cmd == "info")
    {
      showInfo();
    }
    else if (cmd == "list")
    {
      listParameters();
    }
    else if (cmd == "buses")
    {
      listBuses();
    }
    else if (cmd == "get")
    {
      std::size_t idx;
      if (iss >> idx)
      {
        getParameter(idx);
      }
      else
      {
        std::cerr << "Usage: get <index>\n";
      }
    }
    else if (cmd == "set")
    {
      std::size_t idx;
      double val;
      if (iss >> idx >> val)
      {
        setParameter(idx, val);
      }
      else
      {
        std::cerr << "Usage: set <index> <value>\n";
      }
    }
    else if (cmd == "process")
    {
      std::string inFile, outFile;
      if (iss >> inFile >> outFile)
      {
        processFile(inFile, outFile);
      }
      else
      {
        std::cerr << "Usage: process <input.wav> <output.wav>\n";
      }
    }
    else if (cmd == "wclap")
    {
      if constexpr (HasSetWclapPath<PluginType>)
      {
        std::string path;
        if (iss >> path)
        {
          if (mPlugin.setWclapPath(path))
          {
            std::cout << "Loaded WCLAP: " << path << "\n";
          }
          else
          {
            std::cerr << "Failed to load WCLAP: " << path << "\n";
          }
        }
        else
        {
          std::cerr << "Usage: wclap <path>\n";
        }
      }
      else
      {
        std::cerr << "This plugin does not support loading WCLAP files\n";
      }
    }
    else
    {
      std::cerr << "Unknown command: " << cmd << ". Type 'help' for commands.\n";
    }

    return true;
  }

  void printHelp() const
  {
    std::cout << "Commands:\n";
    std::cout << "  info                  Show plugin information\n";
    std::cout << "  list                  List all parameters\n";
    std::cout << "  buses                 List input/output buses\n";
    std::cout << "  get <idx>             Get parameter value by index\n";
    std::cout << "  set <idx> <val>       Set parameter value\n";
    std::cout << "  process <in> <out>    Process audio file (WAV)\n";
    if constexpr (HasSetWclapPath<PluginType>)
    {
      std::cout << "  wclap <path>          Load WCLAP plugin\n";
    }
    std::cout << "  help                  Show this help\n";
    std::cout << "  quit                  Exit\n";
  }

  static std::string unitToString(ParameterUnit unit)
  {
    switch (unit)
    {
      case ParameterUnit::Generic: return "generic";
      case ParameterUnit::Decibels: return "dB";
      case ParameterUnit::Percent: return "%";
      case ParameterUnit::Hertz: return "Hz";
      case ParameterUnit::Milliseconds: return "ms";
      case ParameterUnit::Seconds: return "s";
      case ParameterUnit::Semitones: return "st";
      case ParameterUnit::Cents: return "cents";
      case ParameterUnit::Pan: return "pan";
      default: return "unknown";
    }
  }

  // --- Benchmark helpers ---

#ifdef __APPLE__
  static uint64_t highResolutionNow()
  {
    return mach_absolute_time();
  }

  static double highResolutionDurationUs(uint64_t start, uint64_t end)
  {
    static const double sNanosPerTick = []
    {
      mach_timebase_info_data_t info;
      mach_timebase_info(&info);
      return static_cast<double>(info.numer) / static_cast<double>(info.denom);
    }();
    return static_cast<double>(end - start) * sNanosPerTick / 1000.0;
  }
#else
  static std::chrono::high_resolution_clock::time_point highResolutionNow()
  {
    return std::chrono::high_resolution_clock::now();
  }

  static double highResolutionDurationUs(std::chrono::high_resolution_clock::time_point start,
                                         std::chrono::high_resolution_clock::time_point end)
  {
    return std::chrono::duration<double, std::micro>(end - start).count();
  }
#endif

  void generateSignal(choc::buffer::ChannelArrayBuffer<Sample>& buffer)
  {
    if (mOptions.benchmarkSignal == "silence")
    {
      buffer.clear();
    }
    else if (mOptions.benchmarkSignal == "impulse")
    {
      buffer.clear();
      for (choc::buffer::ChannelCount ch = 0; ch < buffer.getNumChannels(); ++ch)
      {
        buffer.getSample(ch, 0) = static_cast<Sample>(1.0);
      }
    }
    else  // "noise"
    {
      std::mt19937 rng(42);  // Fixed seed for reproducibility
      std::uniform_real_distribution<Sample> dist(static_cast<Sample>(-1.0), static_cast<Sample>(1.0));
      for (choc::buffer::ChannelCount ch = 0; ch < buffer.getNumChannels(); ++ch)
      {
        for (choc::buffer::FrameCount f = 0; f < buffer.getNumFrames(); ++f)
        {
          buffer.getSample(ch, f) = dist(rng);
        }
      }
    }
  }

  void reportBenchmarkResults(std::vector<double>& timingsUs, std::size_t inputChannels, std::size_t outputChannels)
  {
    std::sort(timingsUs.begin(), timingsUs.end());

    const auto count = timingsUs.size();
    const double sum = std::accumulate(timingsUs.begin(), timingsUs.end(), 0.0);
    const double avg = sum / static_cast<double>(count);
    const double median = timingsUs[count / 2];
    const double p95 = timingsUs[static_cast<std::size_t>(static_cast<double>(count) * 0.95)];
    const double p99 = timingsUs[static_cast<std::size_t>(static_cast<double>(count) * 0.99)];
    const double max = timingsUs.back();
    const double budgetUs = (static_cast<double>(mOptions.blockSize) / mOptions.sampleRate) * 1'000'000.0;

    auto cpuPercent = [&](double us) { return (us / budgetUs) * 100.0; };

    if (mOptions.benchmarkJson)
    {
      std::cout << std::fixed << std::setprecision(1);
      std::cout << "{\n";
      std::cout << "  \"plugin\": \"" << PluginType::name() << "\",\n";
      std::cout << "  \"signal\": \"" << mOptions.benchmarkSignal << "\",\n";
      std::cout << "  \"input_channels\": " << inputChannels << ",\n";
      std::cout << "  \"output_channels\": " << outputChannels << ",\n";
      std::cout << "  \"buffer_size\": " << mOptions.blockSize << ",\n";
      std::cout << "  \"sample_rate\": " << static_cast<int>(mOptions.sampleRate) << ",\n";
      std::cout << "  \"iterations\": " << mOptions.benchmarkIterations << ",\n";
      std::cout << "  \"warmup\": " << mOptions.benchmarkWarmup << ",\n";
      std::cout << "  \"budget_us\": " << static_cast<int>(budgetUs) << ",\n";
      std::cout << "  \"timings\": { \"avg_us\": " << avg << ", \"median_us\": " << median
                << ", \"p95_us\": " << p95 << ", \"p99_us\": " << p99 << ", \"max_us\": " << max << " },\n";
      std::cout << "  \"cpu_percent\": { \"avg\": " << cpuPercent(avg) << ", \"median\": " << cpuPercent(median)
                << ", \"p95\": " << cpuPercent(p95) << ", \"p99\": " << cpuPercent(p99)
                << ", \"max\": " << cpuPercent(max) << " }\n";
      std::cout << "}\n";
    }
    else
    {
      std::cout << "Benchmark: " << PluginType::name() << "\n";
      std::cout << "Signal: " << mOptions.benchmarkSignal
                << ", In: " << inputChannels << " ch, Out: " << outputChannels << " ch"
                << ", Buffer: " << mOptions.blockSize << " @ " << static_cast<int>(mOptions.sampleRate) << " Hz\n";
      std::cout << "Iterations: " << mOptions.benchmarkIterations
                << " (warmup: " << mOptions.benchmarkWarmup << ")\n";
      std::cout << "Budget: " << static_cast<int>(budgetUs) << " us per buffer\n\n";

      std::cout << std::fixed << std::setprecision(1);
      std::cout << "  Average: " << std::setw(8) << avg << " us  (" << std::setw(5) << cpuPercent(avg) << "% CPU)\n";
      std::cout << "  Median:  " << std::setw(8) << median << " us  (" << std::setw(5) << cpuPercent(median) << "% CPU)\n";
      std::cout << "  P95:     " << std::setw(8) << p95 << " us  (" << std::setw(5) << cpuPercent(p95) << "% CPU)\n";
      std::cout << "  P99:     " << std::setw(8) << p99 << " us  (" << std::setw(5) << cpuPercent(p99) << "% CPU)\n";
      std::cout << "  Max:     " << std::setw(8) << max << " us  (" << std::setw(5) << cpuPercent(max) << "% CPU)\n";
    }
  }

  PluginType mPlugin;
  Options mOptions;

  // Realtime audio state
  choc::audio::io::AudioMIDIPlayer* mAudioPlayer = nullptr;
  std::atomic<bool> mRunning{false};
  double mSampleRate = 48000.0;
  std::chrono::steady_clock::time_point mStartTime;
  double mCurrentTime = 0.0;

  // Audio processing buffers
  std::vector<const float*> mInputChannelPointers;
  std::vector<float*> mOutputChannelPointers;
  std::vector<float> mSilenceBuffer;
  std::vector<float> mDiscardBuffer;

  // Conversion buffers for double plugins (CHOC audio device provides float only)
  std::vector<Sample> mConvInputBuffer;
  std::vector<Sample> mConvOutputBuffer;
  std::vector<const Sample*> mConvInputPointers;
  std::vector<Sample*> mConvOutputPointers;

  // MIDI file playback
  choc::midi::Sequence mMidiSequence;
  std::optional<choc::midi::Sequence::Iterator> mMidiIterator;

  // Note event queue (for interactive note triggering)
  NoteQueue mNoteQueue;
  int mLastNoteOn = 0;
};

}  // namespace mplug::cli
