#pragma once

#include "mplug_app_adapter.h"

#include <choc/audio/io/choc_AudioMIDIPlayer.h>
#include <choc/containers/choc_ArgumentList.h>
#include <choc/gui/choc_MessageLoop.h>

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>

namespace mplug::app
{

template<Plugin PluginType>
void printUsage()
{
  std::cout << "Usage: " << PluginType::name() << " [options]\n\n";
  std::cout << "Options:\n";
  std::cout << "  --sample-rate <rate>       Audio sample rate (default: system default)\n";
  std::cout << "  --block-size <size>        Audio buffer size in frames (default: 256)\n";
  std::cout << "  --input <device>           Input device name or ID\n";
  std::cout << "  --output <device>          Output device name or ID\n";
  std::cout << "  --list-devices             List available audio/MIDI devices\n";
  std::cout << "  --list-params              List plugin parameters\n";
  std::cout << "  --param <name>=<value>     Set parameter by name\n";
  std::cout << "  --param-idx <idx>=<value>  Set parameter by index\n";
  std::cout << "  --headless                 Run without GUI\n";
  std::cout << "  --screenshot <path>        Capture screenshot to file and exit\n";
  std::cout << "  --screenshot-delay <ms>    Delay before capture (default: 500)\n";
  std::cout << "  --no-io                    Skip audio/MIDI initialization\n";
  std::cout << "  --help                     Show this help message\n";
}

inline void printDevices(choc::audio::io::AudioMIDIPlayer& player)
{
  std::cout << "Audio APIs:\n";
  for (const auto& api : player.getAvailableAudioAPIs())
  {
    std::cout << "  " << api << "\n";
  }

  std::cout << "\nAudio Input Devices:\n";
  for (const auto& device : player.getAvailableInputDevices())
  {
    std::cout << "  [" << device.deviceID << "] " << device.name << "\n";
  }

  std::cout << "\nAudio Output Devices:\n";
  for (const auto& device : player.getAvailableOutputDevices())
  {
    std::cout << "  [" << device.deviceID << "] " << device.name << "\n";
  }

  std::cout << "\nMIDI Input Devices:\n";
  for (const auto& device : player.getAvailableMIDIInputDevices())
  {
    std::cout << "  " << device << "\n";
  }

  std::cout << "\nMIDI Output Devices:\n";
  for (const auto& device : player.getAvailableMIDIOutputDevices())
  {
    std::cout << "  " << device << "\n";
  }

  std::cout << "\nAvailable Sample Rates:\n  ";
  for (const auto& rate : player.getAvailableSampleRates())
  {
    std::cout << rate << " ";
  }
  std::cout << "\n";

  std::cout << "\nAvailable Block Sizes:\n  ";
  for (const auto& size : player.getAvailableBlockSizes())
  {
    std::cout << size << " ";
  }
  std::cout << "\n";
}

template<Plugin PluginType>
void printParameters()
{
  std::cout << "Parameters for " << PluginType::name() << ":\n\n";
  std::cout << "  Index  Name                           Min         Max      Default  Unit\n";
  std::cout << "  -----  -----------------------------  ----------  -------  -------  ----\n";

  for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
  {
    auto info = PluginType::parameterInfo(i);

    const char* unitStr = "";
    switch (info.unit)
    {
      case ParameterUnit::Decibels:
        unitStr = "dB";
        break;
      case ParameterUnit::Percent:
        unitStr = "%";
        break;
      case ParameterUnit::Hertz:
        unitStr = "Hz";
        break;
      case ParameterUnit::Milliseconds:
        unitStr = "ms";
        break;
      case ParameterUnit::Seconds:
        unitStr = "s";
        break;
      case ParameterUnit::Samples:
        unitStr = "smp";
        break;
      case ParameterUnit::Semitones:
        unitStr = "st";
        break;
      case ParameterUnit::Cents:
        unitStr = "ct";
        break;
      case ParameterUnit::Octaves:
        unitStr = "oct";
        break;
      case ParameterUnit::Pan:
        unitStr = "pan";
        break;
      case ParameterUnit::Ratio:
        unitStr = ":1";
        break;
      default:
        break;
    }

    std::cout << "  " << std::setw(5) << i << "  "
              << std::setw(29) << std::left << std::string(info.name).substr(0, 29) << "  " << std::right
              << std::setw(10) << std::fixed << std::setprecision(2) << info.minValue << "  "
              << std::setw(7) << info.maxValue << "  "
              << std::setw(7) << info.defaultValue << "  "
              << unitStr << "\n";
  }
}

inline std::string toLower(std::string s)
{
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c)
  {
    return static_cast<char>(std::tolower(c));
  });
  return s;
}

template<Plugin PluginType>
std::optional<std::size_t> findParameterByName(const std::string& name)
{
  auto nameLower = toLower(name);

  for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
  {
    auto info = PluginType::parameterInfo(i);
    if (toLower(std::string(info.name)) == nameLower || toLower(std::string(info.shortName)) == nameLower)
    {
      return i;
    }
  }
  return std::nullopt;
}

// Result of parsing CLI arguments
template<Plugin PluginType>
struct ParseResult
{
  typename AppAdapter<PluginType>::Options options;
  choc::audio::io::AudioDeviceOptions audioOptions;
  bool shouldListDevices = false;
  bool shouldListParams = false;
  bool shouldShowHelp = false;
  bool hasError = false;
  std::string errorMessage;
  std::string screenshotPath;  // --screenshot /path
  int screenshotDelayMs = 500; // --screenshot-delay
  bool noIO = false;           // --no-io
};

template<Plugin PluginType>
ParseResult<PluginType> parseArguments(int argc, const char* argv[])
{
  ParseResult<PluginType> result;
  choc::ArgumentList args(argc, argv);

  // --help
  if (args.removeIfFound("--help") || args.removeIfFound("-h"))
  {
    result.shouldShowHelp = true;
    return result;
  }

  // --list-devices
  if (args.removeIfFound("--list-devices"))
  {
    result.shouldListDevices = true;
    return result;
  }

  // --list-params
  if (args.removeIfFound("--list-params"))
  {
    result.shouldListParams = true;
    return result;
  }

  // Parse options
  if (auto rate = args.removeValueFor("--sample-rate"))
  {
    result.options.sampleRate = static_cast<uint32_t>(std::stoul(*rate));
  }

  if (auto size = args.removeValueFor("--block-size"))
  {
    result.options.blockSize = static_cast<uint32_t>(std::stoul(*size));
  }

  if (auto device = args.removeValueFor("--input"))
  {
    result.options.inputDevice = *device;
  }

  if (auto device = args.removeValueFor("--output"))
  {
    result.options.outputDevice = *device;
  }

  result.options.headless = args.removeIfFound("--headless");

  // --screenshot /path/to/file.png
  if (auto path = args.removeValueFor("--screenshot"))
  {
    result.screenshotPath = *path;
  }

  // --screenshot-delay <ms>
  if (auto delay = args.removeValueFor("--screenshot-delay"))
  {
    result.screenshotDelayMs = std::stoi(*delay);
  }

  // --no-io (skip audio/MIDI initialization)
  result.noIO = args.removeIfFound("--no-io");

  // Parse --param name=value (by name lookup)
  while (auto paramArg = args.removeValueFor("--param"))
  {
    auto eqPos = paramArg->find('=');
    if (eqPos != std::string::npos)
    {
      auto name = paramArg->substr(0, eqPos);
      auto value = std::stod(paramArg->substr(eqPos + 1));
      auto index = findParameterByName<PluginType>(name);
      if (index.has_value())
      {
        result.options.initialParameters.emplace_back(*index, value);
      }
      else
      {
        result.hasError = true;
        result.errorMessage = "Unknown parameter: " + name;
        return result;
      }
    }
    else
    {
      result.hasError = true;
      result.errorMessage = "Invalid parameter format. Use --param name=value";
      return result;
    }
  }

  // Parse --param-idx idx=value (by index)
  while (auto paramArg = args.removeValueFor("--param-idx"))
  {
    auto eqPos = paramArg->find('=');
    if (eqPos != std::string::npos)
    {
      auto index = std::stoul(paramArg->substr(0, eqPos));
      auto value = std::stod(paramArg->substr(eqPos + 1));
      if (index < PluginType::parameterCount())
      {
        result.options.initialParameters.emplace_back(index, value);
      }
      else
      {
        result.hasError = true;
        result.errorMessage = "Parameter index out of range: " + std::to_string(index);
        return result;
      }
    }
    else
    {
      result.hasError = true;
      result.errorMessage = "Invalid parameter format. Use --param-idx index=value";
      return result;
    }
  }

  // Check for unknown arguments
  if (!args.tokens.empty())
  {
    result.hasError = true;
    result.errorMessage = "Unknown argument: " + args.tokens[0];
    return result;
  }

  // Set up audio device options
  result.audioOptions.sampleRate = result.options.sampleRate;
  result.audioOptions.blockSize = result.options.blockSize;
  result.audioOptions.inputChannelCount = static_cast<uint32_t>(totalInputChannels<PluginType>());
  result.audioOptions.outputChannelCount = static_cast<uint32_t>(totalOutputChannels<PluginType>());

  // Handle device selection by name or ID
  if (!result.options.inputDevice.empty())
  {
    result.audioOptions.inputDeviceID = result.options.inputDevice;
  }

  if (!result.options.outputDevice.empty())
  {
    result.audioOptions.outputDeviceID = result.options.outputDevice;
  }

  return result;
}

template<Plugin PluginType>
int appMain(choc::audio::io::AudioMIDIPlayer& audioPlayer, const ParseResult<PluginType>& parsed)
{
  if (parsed.shouldShowHelp)
  {
    printUsage<PluginType>();
    return 0;
  }

  if (parsed.shouldListDevices)
  {
    printDevices(audioPlayer);
    return 0;
  }

  if (parsed.shouldListParams)
  {
    printParameters<PluginType>();
    return 0;
  }

  if (parsed.hasError)
  {
    std::cerr << parsed.errorMessage << "\n";
    printUsage<PluginType>();
    return 1;
  }

  // Create and run app adapter
  AppAdapter<PluginType> app(parsed.options);

  if (!app.isValid())
  {
    std::cerr << "Failed to initialize: " << app.getError() << "\n";
    return 1;
  }

  return app.run(audioPlayer);
}

} // namespace mplug::app
