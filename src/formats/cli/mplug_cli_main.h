#pragma once

#include "mplug_cli_adapter.h"
#include "mplug_mcp_server.h"
#include "mplug_mcp_tools.h"

#include <choc/audio/io/choc_RtAudioPlayer.h>

#include <algorithm>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace mplug::cli
{

enum class CliCommand
{
  None,
  Help,
  Info,
  ListParams,
  ListBuses,
  GetParam,
  SetParam,
  Process,
  Interactive,
  Realtime,
  Mcp,
  Benchmark
};

template<Plugin PluginType>
struct ParseResult
{
  typename CliAdapter<PluginType>::Options options;
  CliCommand command = CliCommand::None;

  // Command-specific arguments
  std::size_t paramIndex = 0;
  double paramValue = 0.0;
  std::string inputFile;
  std::string outputFile;

  bool hasError = false;
  std::string errorMessage;
};

template<Plugin PluginType>
void printUsage()
{
  std::cout << "Usage: " << PluginType::name() << "-cli [options] <command>\n\n";

  std::cout << "Commands:\n";
  std::cout << "  --help                     Show this help\n";
  std::cout << "  --info                     Show plugin information\n";
  std::cout << "  --list-params              List all parameters with info\n";
  std::cout << "  --list-buses               List input/output buses\n";
  std::cout << "  --get-param <index>        Get parameter value\n";
  std::cout << "  --set-param <index> <val>  Set parameter value\n";
  std::cout << "  --process <in> <out>       Process audio file (WAV)\n";
  std::cout << "  --interactive              Enter interactive REPL mode\n";
  std::cout << "  --realtime                 Run with realtime audio I/O\n";
  std::cout << "  --mcp                      Run as MCP server (for LLM agents)\n";
  std::cout << "  --benchmark                Run DSP benchmark (process loop with timing)\n";

  std::cout << "\nOptions:\n";
  std::cout << "  --sample-rate <rate>       Sample rate for processing (default: 48000)\n";
  std::cout << "  --block-size <size>        Block size for processing (default: 512)\n";
  std::cout << "  --param <idx>=<value>      Set initial parameter value (can repeat)\n";
  std::cout << "  --midi-file <path>         MIDI file for realtime playback\n";
  std::cout << "  --iterations <n>           Benchmark iterations (default: 100000)\n";
  std::cout << "  --warmup <n>               Benchmark warmup iterations (default: 1000)\n";
  std::cout << "  --signal <type>            Benchmark signal: noise, silence, impulse (default: noise)\n";
  std::cout << "  --json                     Output benchmark results as JSON\n";

  if constexpr (HasSetWclapPath<PluginType>)
  {
    std::cout << "  --wclap <path>             Load WCLAP plugin before operations\n";
  }

  std::cout << "\nExamples:\n";
  std::cout << "  " << PluginType::name() << "-cli --info\n";
  std::cout << "  " << PluginType::name() << "-cli --list-params\n";
  std::cout << "  " << PluginType::name() << "-cli --get-param 0\n";
  std::cout << "  " << PluginType::name() << "-cli --set-param 0 50.0\n";
  std::cout << "  " << PluginType::name() << "-cli --process input.wav output.wav\n";
  std::cout << "  " << PluginType::name() << "-cli --param 0=50.0 --process in.wav out.wav\n";
  std::cout << "  " << PluginType::name() << "-cli --interactive\n";
  std::cout << "  " << PluginType::name() << "-cli --realtime\n";
  std::cout << "  " << PluginType::name() << "-cli --realtime --midi-file song.mid\n";
  std::cout << "  " << PluginType::name() << "-cli --benchmark\n";
  std::cout << "  " << PluginType::name() << "-cli --benchmark --block-size 128 --sample-rate 44100\n";
  std::cout << "  " << PluginType::name() << "-cli --benchmark --signal silence --json\n";
  std::cout << "  " << PluginType::name() << "-cli --param 0=12.0 --benchmark --iterations 10000\n";

  if constexpr (HasSetWclapPath<PluginType>)
  {
    std::cout << "  " << PluginType::name() << "-cli --wclap plugin.wclap --info\n";
    std::cout << "  " << PluginType::name() << "-cli --wclap plugin.wclap --realtime\n";
  }

  std::cout << "\nRealtime mode commands (interactive):\n";
  std::cout << "  note-on <note> [vel] [ch]  Trigger note on (MIDI note 0-127)\n";
  std::cout << "  note-off <note> [ch]       Trigger note off\n";
  std::cout << "  note <n> [v] [ms] [ch]     Play note for duration (ms)\n";
  std::cout << "  midi <path>                Load and play MIDI file\n";
  std::cout << "  seek <seconds>             Seek to position in MIDI\n";
  std::cout << "  set <idx> <val>            Set parameter value\n";
  std::cout << "  quit                       Stop and exit\n";
}

// Simple argument parser that handles space-separated values for double-dash options
template<Plugin PluginType>
ParseResult<PluginType> parseArguments(int argc, const char* argv[])
{
  ParseResult<PluginType> result;
  std::vector<std::string> args;

  for (int i = 1; i < argc; ++i)
  {
    args.push_back(argv[i]);
  }

  auto findAndRemove = [&args](const std::string& flag) -> bool
  {
    auto it = std::find(args.begin(), args.end(), flag);
    if (it != args.end())
    {
      args.erase(it);
      return true;
    }
    return false;
  };

  auto findAndRemoveValue = [&args](const std::string& flag) -> std::optional<std::string>
  {
    auto it = std::find(args.begin(), args.end(), flag);
    if (it != args.end())
    {
      auto valueIt = it + 1;
      if (valueIt != args.end() && !valueIt->starts_with("-"))
      {
        std::string value = *valueIt;
        args.erase(it, valueIt + 1);
        return value;
      }
      // Flag found but no value
      args.erase(it);
      return std::nullopt;
    }
    return std::nullopt;
  };

  // Help
  if (findAndRemove("--help") || findAndRemove("-h"))
  {
    result.command = CliCommand::Help;
    return result;
  }

  // Parse options first
  if (auto rate = findAndRemoveValue("--sample-rate"))
  {
    try
    {
      result.options.sampleRate = std::stod(*rate);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid sample rate: " + *rate;
      return result;
    }
  }

  if (auto size = findAndRemoveValue("--block-size"))
  {
    try
    {
      result.options.blockSize = std::stoi(*size);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid block size: " + *size;
      return result;
    }
  }

  if constexpr (HasSetWclapPath<PluginType>)
  {
    if (auto wclap = findAndRemoveValue("--wclap"))
    {
      result.options.wclapPath = *wclap;
    }
  }

  // MIDI file option
  if (auto midiFile = findAndRemoveValue("--midi-file"))
  {
    result.options.midiFile = *midiFile;
  }

  // Benchmark options
  if (auto iter = findAndRemoveValue("--iterations"))
  {
    try
    {
      result.options.benchmarkIterations = std::stoi(*iter);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid iteration count: " + *iter;
      return result;
    }
  }

  if (auto warmup = findAndRemoveValue("--warmup"))
  {
    try
    {
      result.options.benchmarkWarmup = std::stoi(*warmup);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid warmup count: " + *warmup;
      return result;
    }
  }

  if (auto signal = findAndRemoveValue("--signal"))
  {
    if (*signal != "noise" && *signal != "silence" && *signal != "impulse")
    {
      result.hasError = true;
      result.errorMessage = "Invalid signal type: " + *signal + " (expected noise, silence, or impulse)";
      return result;
    }
    result.options.benchmarkSignal = *signal;
  }

  if (findAndRemove("--json"))
  {
    result.options.benchmarkJson = true;
  }

  // Parse initial parameters --param idx=value
  while (auto paramArg = findAndRemoveValue("--param"))
  {
    auto eqPos = paramArg->find('=');
    if (eqPos != std::string::npos)
    {
      try
      {
        auto index = std::stoul(paramArg->substr(0, eqPos));
        auto value = std::stod(paramArg->substr(eqPos + 1));

        if (index >= PluginType::parameterCount())
        {
          result.hasError = true;
          result.errorMessage = "Parameter index out of range: " + std::to_string(index);
          return result;
        }

        result.options.initialParameters.emplace_back(index, value);
      }
      catch (...)
      {
        result.hasError = true;
        result.errorMessage = "Invalid parameter format: " + *paramArg + " (expected idx=value)";
        return result;
      }
    }
    else
    {
      result.hasError = true;
      result.errorMessage = "Invalid parameter format: " + *paramArg + " (expected idx=value)";
      return result;
    }
  }

  // Parse commands (mutually exclusive)
  if (findAndRemove("--info"))
  {
    result.command = CliCommand::Info;
  }
  else if (findAndRemove("--list-params"))
  {
    result.command = CliCommand::ListParams;
  }
  else if (findAndRemove("--list-buses"))
  {
    result.command = CliCommand::ListBuses;
  }
  else if (findAndRemove("--interactive"))
  {
    result.command = CliCommand::Interactive;
  }
  else if (findAndRemove("--realtime"))
  {
    result.command = CliCommand::Realtime;
  }
  else if (findAndRemove("--mcp"))
  {
    result.command = CliCommand::Mcp;
  }
  else if (findAndRemove("--benchmark"))
  {
    result.command = CliCommand::Benchmark;
  }
  else if (auto idx = findAndRemoveValue("--get-param"))
  {
    result.command = CliCommand::GetParam;
    try
    {
      result.paramIndex = std::stoul(*idx);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid parameter index: " + *idx;
      return result;
    }
  }
  else if (auto idx = findAndRemoveValue("--set-param"))
  {
    result.command = CliCommand::SetParam;
    try
    {
      result.paramIndex = std::stoul(*idx);
    }
    catch (...)
    {
      result.hasError = true;
      result.errorMessage = "Invalid parameter index: " + *idx;
      return result;
    }

    if (!args.empty() && !args[0].starts_with("-"))
    {
      try
      {
        result.paramValue = std::stod(args[0]);
        args.erase(args.begin());
      }
      catch (...)
      {
        result.hasError = true;
        result.errorMessage = "Invalid parameter value: " + args[0];
        return result;
      }
    }
    else
    {
      result.hasError = true;
      result.errorMessage = "--set-param requires <index> <value>";
      return result;
    }
  }
  else if (auto inputFile = findAndRemoveValue("--process"))
  {
    result.command = CliCommand::Process;
    result.inputFile = *inputFile;

    if (!args.empty() && !args[0].starts_with("-"))
    {
      result.outputFile = args[0];
      args.erase(args.begin());
    }
    else
    {
      result.hasError = true;
      result.errorMessage = "--process requires <input.wav> <output.wav>";
      return result;
    }
  }

  // Check for unknown args
  if (!args.empty())
  {
    result.hasError = true;
    result.errorMessage = "Unknown argument: " + args[0];
  }

  return result;
}

template<Plugin PluginType>
int runCli(int argc, const char* argv[])
{
  auto parsed = parseArguments<PluginType>(argc, argv);

  if (parsed.hasError)
  {
    std::cerr << "Error: " << parsed.errorMessage << "\n\n";
    printUsage<PluginType>();
    return 1;
  }

  CliAdapter<PluginType> cli(parsed.options);

  // Initialize plugin (load WCLAP, apply initial params)
  if (int initResult = cli.initialize(); initResult != 0)
  {
    return initResult;
  }

  switch (parsed.command)
  {
    case CliCommand::Help:
      printUsage<PluginType>();
      return 0;

    case CliCommand::Info:
      return cli.showInfo();

    case CliCommand::ListParams:
      return cli.listParameters();

    case CliCommand::ListBuses:
      return cli.listBuses();

    case CliCommand::GetParam:
      return cli.getParameter(parsed.paramIndex);

    case CliCommand::SetParam:
      return cli.setParameter(parsed.paramIndex, parsed.paramValue);

    case CliCommand::Process:
      return cli.processFile(parsed.inputFile, parsed.outputFile);

    case CliCommand::Interactive:
      return cli.runInteractive();

    case CliCommand::Realtime:
    {
      // Set up audio device options
      choc::audio::io::AudioDeviceOptions audioOptions;
      audioOptions.sampleRate = static_cast<uint32_t>(parsed.options.sampleRate);
      audioOptions.blockSize = static_cast<uint32_t>(parsed.options.blockSize);
      audioOptions.inputChannelCount = static_cast<uint32_t>(totalInputChannels<PluginType>());
      audioOptions.outputChannelCount = static_cast<uint32_t>(totalOutputChannels<PluginType>());

      // Create audio player
      choc::audio::io::RtAudioMIDIPlayer audioPlayer(audioOptions, [](const std::string& msg)
      {
        std::cout << "[Audio] " << msg << "\n";
      });

      return cli.runRealtime(audioPlayer);
    }

    case CliCommand::Mcp:
    {
      mcp::McpServer server;
      server.setExecutablePath(argv[0]);
      mcp::registerPluginTools<PluginType>(server, cli);
      return server.run();
    }

    case CliCommand::Benchmark:
      return cli.runBenchmark();

    case CliCommand::None:
    default:
      printUsage<PluginType>();
      return 0;
  }
}

}  // namespace mplug::cli

// Entry point macro
#define MPLUG_CLI(PluginClass)                          \
  int main(int argc, const char* argv[])                \
  {                                                     \
    return mplug::cli::runCli<PluginClass>(argc, argv); \
  }
