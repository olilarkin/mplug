#pragma once

#include "mplug_cli_adapter.h"
#include "mplug_mcp_server.h"

#include <choc/text/choc_JSON.h>

#include <stdexcept>
#include <string>

namespace mplug::mcp
{

// Helper to convert ParameterUnit to string
inline std::string unitToString(ParameterUnit unit)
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

// Helper to create a JSON Schema object
inline choc::value::Value makeObjectSchema()
{
  return choc::json::create("type", "object", "properties", choc::value::createObject(""));
}

inline choc::value::Value makeObjectSchema(const std::string& prop1, choc::value::Value schema1)
{
  auto properties = choc::value::createObject("");
  properties.addMember(prop1, schema1);
  return choc::json::create("type", "object", "properties", properties);
}

inline choc::value::Value makeObjectSchema(const std::string& prop1, choc::value::Value schema1,
                                           const std::string& prop2, choc::value::Value schema2)
{
  auto properties = choc::value::createObject("");
  properties.addMember(prop1, schema1);
  properties.addMember(prop2, schema2);
  return choc::json::create("type", "object", "properties", properties);
}

inline choc::value::Value makeObjectSchema(const std::string& prop1, choc::value::Value schema1,
                                           const std::string& prop2, choc::value::Value schema2,
                                           const std::string& prop3, choc::value::Value schema3)
{
  auto properties = choc::value::createObject("");
  properties.addMember(prop1, schema1);
  properties.addMember(prop2, schema2);
  properties.addMember(prop3, schema3);
  return choc::json::create("type", "object", "properties", properties);
}

inline choc::value::Value numberSchema(const std::string& description = "")
{
  if (description.empty())
  {
    return choc::json::create("type", "number");
  }
  return choc::json::create("type", "number", "description", description);
}

inline choc::value::Value integerSchema(const std::string& description = "")
{
  if (description.empty())
  {
    return choc::json::create("type", "integer");
  }
  return choc::json::create("type", "integer", "description", description);
}

inline choc::value::Value stringSchema(const std::string& description = "")
{
  if (description.empty())
  {
    return choc::json::create("type", "string");
  }
  return choc::json::create("type", "string", "description", description);
}

template<mplug::Plugin PluginType>
void registerPluginTools(McpServer& server, cli::CliAdapter<PluginType>& adapter)
{
  // Use adapter's static forwarding methods (lambdas can't access template params directly)
  using Adapter = cli::CliAdapter<PluginType>;

  // get_plugin_info - Get plugin metadata
  server.registerTool(
      "get_plugin_info",
      "Get plugin name, bus configuration, and parameter count",
      makeObjectSchema(),
      [](const choc::value::Value&)
      {
        return choc::json::create(
            "name", std::string(Adapter::name()),
            "inputBuses", static_cast<int>(Adapter::inputBusCount()),
            "outputBuses", static_cast<int>(Adapter::outputBusCount()),
            "parameterCount", static_cast<int>(Adapter::parameterCount()));
      });

  // list_parameters - List all parameters with full info
  server.registerTool(
      "list_parameters",
      "List all parameters with index, name, current value, range, and unit",
      makeObjectSchema(),
      [&adapter](const choc::value::Value&)
      {
        auto params = choc::value::createEmptyArray();

        for (std::size_t i = 0; i < Adapter::parameterCount(); ++i)
        {
          auto info = Adapter::parameterInfo(i);
          auto param = choc::json::create(
              "index", static_cast<int>(i),
              "name", std::string(info.name),
              "value", adapter.getParameterValue(i),
              "min", info.minValue,
              "max", info.maxValue,
              "default", info.defaultValue,
              "unit", unitToString(info.unit));
          params.addArrayElement(param);
        }

        return choc::json::create("parameters", params);
      });

  // get_parameter - Get single parameter value
  server.registerTool(
      "get_parameter",
      "Get the current value of a parameter by index",
      makeObjectSchema("index", integerSchema("Parameter index (0-based)")),
      [&adapter](const choc::value::Value& args)
      {
        if (!args.hasObjectMember("index"))
        {
          throw std::runtime_error("Missing required parameter: index");
        }

        auto index = static_cast<std::size_t>(args["index"].get<int>());

        if (index >= Adapter::parameterCount())
        {
          throw std::runtime_error("Parameter index out of range: " + std::to_string(index));
        }

        auto info = Adapter::parameterInfo(index);
        return choc::json::create(
            "index", static_cast<int>(index),
            "name", std::string(info.name),
            "value", adapter.getParameterValue(index),
            "min", info.minValue,
            "max", info.maxValue);
      });

  // set_parameter - Set parameter value
  server.registerTool(
      "set_parameter",
      "Set a parameter value by index",
      makeObjectSchema(
          "index", integerSchema("Parameter index (0-based)"),
          "value", numberSchema("New parameter value")),
      [&adapter](const choc::value::Value& args)
      {
        if (!args.hasObjectMember("index"))
        {
          throw std::runtime_error("Missing required parameter: index");
        }
        if (!args.hasObjectMember("value"))
        {
          throw std::runtime_error("Missing required parameter: value");
        }

        auto index = static_cast<std::size_t>(args["index"].get<int>());
        auto value = args["value"].get<double>();

        if (index >= Adapter::parameterCount())
        {
          throw std::runtime_error("Parameter index out of range: " + std::to_string(index));
        }

        adapter.setParameterValue(index, value);

        auto info = Adapter::parameterInfo(index);
        return choc::json::create(
            "index", static_cast<int>(index),
            "name", std::string(info.name),
            "value", adapter.getParameterValue(index));
      });

  // list_buses - List audio bus configuration
  server.registerTool(
      "list_buses",
      "List input and output audio buses with channel counts",
      makeObjectSchema(),
      [](const choc::value::Value&)
      {
        auto inputs = choc::value::createEmptyArray();
        for (std::size_t i = 0; i < Adapter::inputBusCount(); ++i)
        {
          auto info = Adapter::inputBusInfo(i);
          auto bus = choc::json::create(
              "index", static_cast<int>(i),
              "name", std::string(info.name),
              "channels", static_cast<int>(info.channelCount));
          inputs.addArrayElement(bus);
        }

        auto outputs = choc::value::createEmptyArray();
        for (std::size_t i = 0; i < Adapter::outputBusCount(); ++i)
        {
          auto info = Adapter::outputBusInfo(i);
          auto bus = choc::json::create(
              "index", static_cast<int>(i),
              "name", std::string(info.name),
              "channels", static_cast<int>(info.channelCount));
          outputs.addArrayElement(bus);
        }

        return choc::json::create("inputs", inputs, "outputs", outputs);
      });

  // process_audio - Process WAV file
  server.registerTool(
      "process_audio",
      "Process a WAV audio file through the plugin",
      makeObjectSchema(
          "input", stringSchema("Input WAV file path"),
          "output", stringSchema("Output WAV file path")),
      [&adapter](const choc::value::Value& args)
      {
        if (!args.hasObjectMember("input"))
        {
          throw std::runtime_error("Missing required parameter: input");
        }
        if (!args.hasObjectMember("output"))
        {
          throw std::runtime_error("Missing required parameter: output");
        }

        auto inputPath = args["input"].toString();
        auto outputPath = args["output"].toString();

        // Use processFile but capture stdout - for now just run it
        int result = adapter.processFile(inputPath, outputPath);

        if (result != 0)
        {
          throw std::runtime_error("Failed to process audio file");
        }

        return choc::json::create(
            "success", true,
            "input", inputPath,
            "output", outputPath);
      });

  // note_on - Trigger MIDI note on (for synth plugins)
  server.registerTool(
      "note_on",
      "Trigger a MIDI note on event (for instrument plugins)",
      makeObjectSchema(
          "note", integerSchema("MIDI note number (0-127)"),
          "velocity", integerSchema("Note velocity (0-127, default 100)"),
          "channel", integerSchema("MIDI channel (0-15, default 0)")),
      [](const choc::value::Value& args)
      {
        if (!args.hasObjectMember("note"))
        {
          throw std::runtime_error("Missing required parameter: note");
        }

        auto note = args["note"].get<int>();
        auto velocity = args.hasObjectMember("velocity") ? args["velocity"].get<int>() : 100;
        auto channel = args.hasObjectMember("channel") ? args["channel"].get<int>() : 0;

        // Note: This would need realtime audio context to work
        // For now, return the note info
        return choc::json::create(
            "note", note,
            "velocity", velocity,
            "channel", channel,
            "message", "Note on triggered (requires realtime mode for audio output)");
      });

  // note_off - Trigger MIDI note off
  server.registerTool(
      "note_off",
      "Trigger a MIDI note off event",
      makeObjectSchema(
          "note", integerSchema("MIDI note number (0-127)"),
          "channel", integerSchema("MIDI channel (0-15, default 0)")),
      [](const choc::value::Value& args)
      {
        if (!args.hasObjectMember("note"))
        {
          throw std::runtime_error("Missing required parameter: note");
        }

        auto note = args["note"].get<int>();
        auto channel = args.hasObjectMember("channel") ? args["channel"].get<int>() : 0;

        return choc::json::create(
            "note", note,
            "channel", channel,
            "message", "Note off triggered (requires realtime mode for audio output)");
      });

  // Conditionally register load_wclap if plugin supports it
  if constexpr (Adapter::hasWclapSupport())
  {
    server.registerTool(
        "load_wclap",
        "Load a WCLAP (WebAssembly CLAP) plugin",
        makeObjectSchema("path", stringSchema("Path to the .wclap file")),
        [&adapter](const choc::value::Value& args)
        {
          if (!args.hasObjectMember("path"))
          {
            throw std::runtime_error("Missing required parameter: path");
          }

          auto path = args["path"].toString();

          if (!adapter.loadWclap(path))
          {
            throw std::runtime_error("Failed to load WCLAP: " + path);
          }

          return choc::json::create(
              "success", true,
              "path", path);
        });
  }
}

}  // namespace mplug::mcp
