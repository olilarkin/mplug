#pragma once

#include "mplug_max_support.h"

#include <mplug/mplug_parameter_format.h>

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>
#include <c74_min.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace mplug::max
{

template<typename T>
inline constexpr bool is_max_sample_compatible_v =
  std::is_same_v<T, c74::min::sample>;

template<class Derived, Plugin PluginType>
class MaxExternal : public c74::min::object<Derived>,
                    public c74::min::vector_operator<>
{
  using PluginSample = SampleTypeOf<PluginType>;

  static_assert(::mplug::totalOutputChannels<PluginType>() > 0,
                "Max/MSP externals require at least one audio output channel");
  static_assert(!::mplug::hasFlexibleChannels<PluginType>(),
                "Flexible-channel plugins are not supported by the Max/MSP adapter yet");

public:
  explicit MaxExternal(const c74::min::atoms& = {})
  {
    mInputLayout = flattenInputBuses<PluginType>();
    mOutputLayout = flattenOutputBuses<PluginType>();
    mMidiQueue.reset(256);

    createInlets();
    createOutlets();
    createParameterAttributes();
    createMidiMessage();
  }

  c74::min::message<> dspsetup {
    this,
    "dspsetup",
    MIN_FUNCTION
    {
      if (args.size() >= 2)
      {
        const auto sampleRate = static_cast<double>(args[0]);
        const auto vectorSize = static_cast<int>(args[1]);
        preparePlugin(sampleRate, vectorSize);
      }
      return {};
    }
  };

  c74::min::message<> maxclass_setup {
    this,
    "maxclass_setup",
    MIN_FUNCTION
    {
      return {};
    }
  };

  void operator()(c74::min::audio_bundle input, c74::min::audio_bundle output)
  {
    const auto frameCount = static_cast<std::size_t>(
      std::max(input.frame_count(), output.frame_count()));

    if (frameCount == 0)
      return;

    if (frameCount > mPreparedBlockSize)
      preparePlugin(mPreparedSampleRate, static_cast<int>(frameCount));

    drainMidiQueue();

    if constexpr (is_max_sample_compatible_v<PluginSample>)
    {
      bindDirectBuffers(input, output, frameCount);
      processBoundBuffers(frameCount);
    }
    else
    {
      bindConvertedBuffers(input, output, frameCount);
      processBoundBuffers(frameCount);
      copyConvertedOutputs(output, frameCount);
    }
  }

protected:
  void preparePlugin(double sampleRate, int vectorSize)
  {
    if (sampleRate <= 0.0)
      sampleRate = 44100.0;
    if (vectorSize <= 0)
      vectorSize = 64;

    mPreparedSampleRate = sampleRate;
    mPreparedBlockSize = static_cast<std::size_t>(vectorSize);

    mPlugin.reset();
    mPlugin.prepare(sampleRate, vectorSize);

    const auto inputChannelCount = static_cast<std::size_t>(totalInputChannels<PluginType>());
    const auto outputChannelCount = static_cast<std::size_t>(totalOutputChannels<PluginType>());

    mInputPointers.assign(inputChannelCount, nullptr);
    mOutputPointers.assign(outputChannelCount, nullptr);
    mSilenceBuffer.assign(mPreparedBlockSize, PluginSample{0});
    mConvertedInputBuffer.assign(inputChannelCount * mPreparedBlockSize, PluginSample{0});
    mConvertedOutputBuffer.assign(outputChannelCount * mPreparedBlockSize, PluginSample{0});
  }

private:
  struct ParameterAttributeHolder
  {
    std::size_t index = 0;
    ParameterInfo info{};
    std::string name;
    std::string title;
    std::string description;
    std::unique_ptr<c74::min::attribute<c74::min::number, c74::min::threadsafe::yes>> attribute;
  };

  void createInlets()
  {
    const auto inputChannelCount = static_cast<std::size_t>(totalInputChannels<PluginType>());

    if (inputChannelCount == 0)
    {
      mMessageInlet = std::make_unique<c74::min::inlet<>>(this, "(messages) Control and MIDI");
      return;
    }

    for (const auto& bus : mInputLayout)
    {
      for (int channel = 0; channel < bus.channelCount; ++channel)
      {
        std::string description = "(" + bus.name + " signal " + std::to_string(channel + 1) + ")";
        if (bus.optional)
          description += " optional";
        mSignalInlets.push_back(std::make_unique<c74::min::inlet<>>(this, description.c_str(), "signal"));
      }
    }
  }

  void createOutlets()
  {
    for (const auto& bus : mOutputLayout)
    {
      for (int channel = 0; channel < bus.channelCount; ++channel)
      {
        std::string description = "(" + bus.name + " signal " + std::to_string(channel + 1) + ")";
        mSignalOutlets.push_back(std::make_unique<c74::min::outlet<>>(this, description.c_str(), "signal"));
      }
    }
  }

  void createParameterAttributes()
  {
    for (const auto& binding : buildParameterBindings<PluginType>())
    {
      auto holder = std::make_unique<ParameterAttributeHolder>();
      holder->index = binding.index;
      holder->info = binding.info;
      holder->name = binding.attributeName;
      holder->title = std::string(binding.info.name);
      holder->description = makeParameterDescription(binding.info);

      holder->attribute = std::make_unique<c74::min::attribute<c74::min::number, c74::min::threadsafe::yes>>(
        this,
        holder->name.c_str(),
        binding.info.defaultValue,
        c74::min::title { holder->title.c_str() },
        c74::min::description { holder->description.c_str() },
        c74::min::range { binding.info.minValue, binding.info.maxValue },
        c74::min::readonly { binding.info.isReadOnly() },
        c74::min::setter {
          [this, info = binding.info, index = binding.index](const c74::min::atoms& args, int) -> c74::min::atoms
          {
            if (args.empty())
              return {};

            double value = static_cast<double>(args[0]);
            if (!std::isfinite(value))
              return args;

            value = std::clamp(value, info.minValue, info.maxValue);
            mPlugin.setParameterValue(index, value);
            return args;
          }
        }
      );

      mPlugin.setParameterValue(binding.index, binding.info.defaultValue);
      mParameterAttributes.push_back(std::move(holder));
    }
  }

  void createMidiMessage()
  {
    if constexpr (!processesMidi<PluginType>())
    {
      return;
    }

    mMidiEventMessage = std::make_unique<c74::min::message<c74::min::threadsafe::yes>>(
      this,
      "midievent",
      "Send raw MIDI bytes, e.g. midievent 144 60 100",
      [this](const c74::min::atoms& args, int) -> c74::min::atoms
      {
        std::array<uint8_t, 3> bytes{};
        std::size_t byteCount = 0;

        for (const auto& atom : args)
        {
          if (byteCount >= bytes.size())
            break;

          const auto value = static_cast<long>(atom);
          if (value < 0 || value > 255)
            return {};
          bytes[byteCount++] = static_cast<uint8_t>(value);
        }

        if (byteCount == 0)
          return {};

        const auto expectedBytes = midiDataBytesRequired(bytes.front());
        if (expectedBytes <= 0 || static_cast<int>(byteCount) < expectedBytes)
          return {};

        if (const auto event = parseMidiBytes(std::span<const uint8_t>(bytes.data(), static_cast<std::size_t>(expectedBytes))))
          mMidiQueue.push(*event);

        return {};
      });
  }

  void drainMidiQueue()
  {
    mMidiEvents.clear();

    if constexpr (!hasMidiProcess<PluginType>())
      return;

    MidiEvent event;
    while (mMidiQueue.pop(event))
      mMidiEvents.push_back(event);
  }

  void bindDirectBuffers(c74::min::audio_bundle input, c74::min::audio_bundle output, std::size_t frameCount)
  {
    const auto inputChannels = std::min<std::size_t>(mInputPointers.size(), static_cast<std::size_t>(input.channel_count()));
    for (std::size_t channel = 0; channel < inputChannels; ++channel)
      mInputPointers[channel] = reinterpret_cast<const PluginSample*>(input.samples(channel));
    for (std::size_t channel = inputChannels; channel < mInputPointers.size(); ++channel)
      mInputPointers[channel] = mSilenceBuffer.data();

    const auto outputChannels = std::min<std::size_t>(mOutputPointers.size(), static_cast<std::size_t>(output.channel_count()));
    for (std::size_t channel = 0; channel < outputChannels; ++channel)
      mOutputPointers[channel] = reinterpret_cast<PluginSample*>(output.samples(channel));
    for (std::size_t channel = outputChannels; channel < mOutputPointers.size(); ++channel)
      mOutputPointers[channel] = mSilenceBuffer.data();

    (void)frameCount;
  }

  void bindConvertedBuffers(c74::min::audio_bundle input, c74::min::audio_bundle output, std::size_t frameCount)
  {
    const auto inputChannels = std::min<std::size_t>(mInputPointers.size(), static_cast<std::size_t>(input.channel_count()));
    for (std::size_t channel = 0; channel < inputChannels; ++channel)
    {
      auto* destination = mConvertedInputBuffer.data() + channel * mPreparedBlockSize;
      const auto* source = input.samples(channel);
      for (std::size_t frame = 0; frame < frameCount; ++frame)
        destination[frame] = static_cast<PluginSample>(source[frame]);
      mInputPointers[channel] = destination;
    }

    for (std::size_t channel = inputChannels; channel < mInputPointers.size(); ++channel)
      mInputPointers[channel] = mSilenceBuffer.data();

    const auto outputChannels = std::min<std::size_t>(mOutputPointers.size(), static_cast<std::size_t>(output.channel_count()));
    for (std::size_t channel = 0; channel < outputChannels; ++channel)
    {
      auto* destination = mConvertedOutputBuffer.data() + channel * mPreparedBlockSize;
      std::fill_n(destination, frameCount, PluginSample{0});
      mOutputPointers[channel] = destination;
    }

    for (std::size_t channel = outputChannels; channel < mOutputPointers.size(); ++channel)
      mOutputPointers[channel] = mSilenceBuffer.data();
  }

  void copyConvertedOutputs(c74::min::audio_bundle output, std::size_t frameCount)
  {
    const auto outputChannels = std::min<std::size_t>(mOutputPointers.size(), static_cast<std::size_t>(output.channel_count()));
    for (std::size_t channel = 0; channel < outputChannels; ++channel)
    {
      const auto* source = mConvertedOutputBuffer.data() + channel * mPreparedBlockSize;
      auto* destination = output.samples(channel);
      for (std::size_t frame = 0; frame < frameCount; ++frame)
        destination[frame] = static_cast<c74::min::sample>(source[frame]);
    }
  }

  void processBoundBuffers(std::size_t frameCount)
  {
    auto inputView = choc::buffer::createChannelArrayView(
      const_cast<const PluginSample* const*>(mInputPointers.data()),
      static_cast<choc::buffer::ChannelCount>(mInputPointers.size()),
      static_cast<choc::buffer::FrameCount>(frameCount));

    auto outputView = choc::buffer::createChannelArrayView(
      mOutputPointers.data(),
      static_cast<choc::buffer::ChannelCount>(mOutputPointers.size()),
      static_cast<choc::buffer::FrameCount>(frameCount));

    if constexpr (hasMidiProcess<PluginType>())
      mPlugin.process(inputView, outputView, MidiEventsView{mMidiEvents});
    else
      mPlugin.process(inputView, outputView);
  }

  PluginType mPlugin;
  std::vector<FlattenedBusInfo> mInputLayout;
  std::vector<FlattenedBusInfo> mOutputLayout;

  std::unique_ptr<c74::min::inlet<>> mMessageInlet;
  std::vector<std::unique_ptr<c74::min::inlet<>>> mSignalInlets;
  std::vector<std::unique_ptr<c74::min::outlet<>>> mSignalOutlets;
  std::vector<std::unique_ptr<ParameterAttributeHolder>> mParameterAttributes;
  std::unique_ptr<c74::min::message<c74::min::threadsafe::yes>> mMidiEventMessage;

  double mPreparedSampleRate = 44100.0;
  std::size_t mPreparedBlockSize = 64;
  std::vector<const PluginSample*> mInputPointers;
  std::vector<PluginSample*> mOutputPointers;
  std::vector<PluginSample> mSilenceBuffer;
  std::vector<PluginSample> mConvertedInputBuffer;
  std::vector<PluginSample> mConvertedOutputBuffer;

  choc::fifo::SingleReaderSingleWriterFIFO<MidiEvent> mMidiQueue;
  std::vector<MidiEvent> mMidiEvents;
};

} // namespace mplug::max

#define MPLUG_MAX_EXTERNAL_NAMED(ClassToken, PluginClass, MaxNameLiteral)                                             \
  static_assert(::mplug::Plugin<PluginClass>, #PluginClass " must satisfy the mplug::Plugin concept");               \
  static_assert(::mplug::totalOutputChannels<PluginClass>() > 0,                                                      \
                #PluginClass " must have at least one audio output channel for Max/MSP");                            \
  static_assert(!::mplug::hasFlexibleChannels<PluginClass>(),                                                         \
                #PluginClass " cannot use flexible channels in the Max/MSP adapter");                                \
  class ClassToken : public ::mplug::max::MaxExternal<ClassToken, PluginClass>                                       \
  {                                                                                                                   \
  public:                                                                                                             \
    ClassToken(const c74::min::atoms& args = {})                                                                      \
      : ::mplug::max::MaxExternal<ClassToken, PluginClass>(args)                                                      \
    {                                                                                                                 \
    }                                                                                                                 \
  };                                                                                                                  \
  void ext_main(void* r)                                                                                              \
  {                                                                                                                   \
    c74::min::wrap_as_max_external<ClassToken>(#ClassToken, MaxNameLiteral, r);                                      \
  }

#define MPLUG_MAX_EXTERNAL(ClassToken, PluginClass)                                                                   \
  MPLUG_MAX_EXTERNAL_NAMED(ClassToken, PluginClass, __FILE__)
