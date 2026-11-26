#pragma once

#include <mplug/mplug_parameter_format.h>
#include <mplug/mplug_plugin.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mplug::max
{

struct FlattenedBusInfo
{
  std::size_t busIndex = 0;
  int firstChannel = 0;
  int channelCount = 0;
  BusType type = BusType::Main;
  bool optional = false;
  std::string name;
};

struct ParameterBinding
{
  std::size_t index = 0;
  ParameterInfo info{};
  std::string attributeName;
};

enum class MaxSupportIssue
{
  None,
  NoAudioOutput,
  FlexibleChannels
};

struct MaxSupportStatus
{
  bool supported = false;
  MaxSupportIssue issue = MaxSupportIssue::None;
  std::string_view message;
};

inline std::string sanitizeParameterName(std::string_view name)
{
  std::string result;
  result.reserve(name.size());

  bool lastWasUnderscore = false;
  for (char ch : name)
  {
    const auto uch = static_cast<unsigned char>(ch);
    if ((uch >= 'a' && uch <= 'z') || (uch >= '0' && uch <= '9'))
    {
      result.push_back(ch);
      lastWasUnderscore = false;
    }
    else if (uch >= 'A' && uch <= 'Z')
    {
      result.push_back(static_cast<char>(uch - 'A' + 'a'));
      lastWasUnderscore = false;
    }
    else if (!lastWasUnderscore)
    {
      result.push_back('_');
      lastWasUnderscore = true;
    }
  }

  while (!result.empty() && result.front() == '_')
    result.erase(result.begin());
  while (!result.empty() && result.back() == '_')
    result.pop_back();

  if (result.empty())
    result = "param";

  if (!result.empty() && result.front() >= '0' && result.front() <= '9')
    result.insert(0, "param_");

  return result;
}

inline std::string deriveDefaultObjectName(std::string_view pluginId)
{
  auto firstDot = pluginId.find('.');
  std::string name;
  if (firstDot == std::string_view::npos || firstDot + 1 >= pluginId.size())
    name = std::string(pluginId);
  else
    name = std::string(pluginId.substr(firstDot + 1));

  if (name.empty())
    name = "mplug";

  if (name.back() != '~')
    name.push_back('~');

  return name;
}

inline std::string makeClassIdentifier(std::string_view objectName)
{
  std::string identifier;
  identifier.reserve(objectName.size() + 8);

  for (char ch : objectName)
  {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))
      identifier.push_back(ch);
    else if (ch == '~')
      identifier += "_tilde";
    else
      identifier.push_back('_');
  }

  while (!identifier.empty() && identifier.front() == '_')
    identifier.erase(identifier.begin());
  while (!identifier.empty() && identifier.back() == '_')
    identifier.pop_back();

  if (identifier.empty())
    identifier = "mplug_tilde";

  if (identifier.front() >= '0' && identifier.front() <= '9')
    identifier.insert(0, "mplug_");

  return identifier;
}

template<Plugin PluginType>
constexpr MaxSupportStatus maxSupportStatus()
{
  if constexpr (totalOutputChannels<PluginType>() <= 0)
  {
    return {false, MaxSupportIssue::NoAudioOutput, "Max/MSP externals require at least one audio output channel"};
  }

  if constexpr (hasFlexibleChannels<PluginType>())
  {
    return {false, MaxSupportIssue::FlexibleChannels,
            "Flexible-channel plugins are not supported by the Max/MSP adapter yet"};
  }

  return {true, MaxSupportIssue::None, ""};
}

template<Plugin PluginType>
inline std::vector<FlattenedBusInfo> flattenInputBuses()
{
  std::vector<FlattenedBusInfo> layout;
  layout.reserve(PluginType::inputBusCount());

  int channelOffset = 0;
  for (std::size_t busIndex = 0; busIndex < PluginType::inputBusCount(); ++busIndex)
  {
    const auto info = PluginType::inputBusInfo(busIndex);
    if (info.channelCount <= 0)
      continue;

    layout.push_back(FlattenedBusInfo{
      .busIndex = busIndex,
      .firstChannel = channelOffset,
      .channelCount = info.channelCount,
      .type = info.type,
      .optional = info.isOptional(),
      .name = std::string(info.name)
    });
    channelOffset += info.channelCount;
  }

  return layout;
}

template<Plugin PluginType>
inline std::vector<FlattenedBusInfo> flattenOutputBuses()
{
  std::vector<FlattenedBusInfo> layout;
  layout.reserve(PluginType::outputBusCount());

  int channelOffset = 0;
  for (std::size_t busIndex = 0; busIndex < PluginType::outputBusCount(); ++busIndex)
  {
    const auto info = PluginType::outputBusInfo(busIndex);
    if (info.channelCount <= 0)
      continue;

    layout.push_back(FlattenedBusInfo{
      .busIndex = busIndex,
      .firstChannel = channelOffset,
      .channelCount = info.channelCount,
      .type = info.type,
      .optional = info.isOptional(),
      .name = std::string(info.name)
    });
    channelOffset += info.channelCount;
  }

  return layout;
}

template<Plugin PluginType>
inline std::vector<ParameterBinding> buildParameterBindings()
{
  std::vector<ParameterBinding> bindings;
  bindings.reserve(PluginType::parameterCount());

  std::map<std::string, int> counts;
  for (std::size_t index = 0; index < PluginType::parameterCount(); ++index)
  {
    auto info = PluginType::parameterInfo(index);
    auto baseName = sanitizeParameterName(info.name);

    if (baseName == "param" && !info.shortName.empty())
      baseName = sanitizeParameterName(info.shortName);
    if (baseName == "param")
      baseName = "param_" + std::to_string(index);

    auto [it, inserted] = counts.emplace(baseName, 1);
    std::string attributeName = baseName;
    if (!inserted)
    {
      ++it->second;
      attributeName += "_" + std::to_string(it->second);
    }

    bindings.push_back(ParameterBinding{
      .index = index,
      .info = info,
      .attributeName = std::move(attributeName)
    });
  }

  return bindings;
}

inline bool parameterUsesIntegerAttribute(const ParameterInfo& info)
{
  if (!info.isStepped())
    return false;

  return std::floor(info.minValue) == info.minValue
      && std::floor(info.maxValue) == info.maxValue
      && std::floor(info.defaultValue) == info.defaultValue;
}

// "<min> to <max>, default <default>" using the same display strings hosts show.
inline std::string makeParameterSummary(const ParameterInfo& info)
{
  auto summary = std::format("{} to {}, default {}", formatParameterValue(info, info.minValue), formatParameterValue(info, info.maxValue),
                             formatParameterValue(info, info.defaultValue));

  if (info.isStepped())
    summary += ", stepped";
  if (info.isReadOnly())
    summary += ", read-only";

  return summary;
}

inline std::string makeParameterDescription(const ParameterInfo& info)
{
  return "Range " + makeParameterSummary(info);
}

inline int midiDataBytesRequired(uint8_t statusByte)
{
  switch (statusByte & 0xF0)
  {
    case 0x80:
    case 0x90:
    case 0xA0:
    case 0xB0:
    case 0xE0:
      return 3;

    case 0xC0:
    case 0xD0:
      return 2;

    default:
      return 0;
  }
}

inline float normalizeMidi7Bit(uint8_t value)
{
  return static_cast<float>(value) / 127.0f;
}

inline float normalizePitchBend(uint8_t lsb, uint8_t msb)
{
  const int raw = static_cast<int>(lsb) | (static_cast<int>(msb) << 7);
  if (raw >= 8192)
    return static_cast<float>(raw - 8192) / 8191.0f;
  return static_cast<float>(raw - 8192) / 8192.0f;
}

inline std::optional<MidiEvent> parseMidiBytes(std::span<const uint8_t> bytes, int32_t sampleOffset = 0)
{
  if (bytes.empty())
    return std::nullopt;

  const auto status = bytes.front();
  const auto command = static_cast<uint8_t>(status & 0xF0);
  const auto channel = static_cast<uint8_t>(status & 0x0F);

  switch (command)
  {
    case 0x80:
      if (bytes.size() < 3)
        return std::nullopt;
      return MidiEvent::noteOff(channel, bytes[1], normalizeMidi7Bit(bytes[2]), sampleOffset);

    case 0x90:
      if (bytes.size() < 3)
        return std::nullopt;
      if (bytes[2] == 0)
        return MidiEvent::noteOff(channel, bytes[1], 0.0f, sampleOffset);
      return MidiEvent::noteOn(channel, bytes[1], normalizeMidi7Bit(bytes[2]), sampleOffset);

    case 0xA0:
      if (bytes.size() < 3)
        return std::nullopt;
      {
        MidiEvent event;
        event.type = MidiEvent::Type::Aftertouch;
        event.sampleOffset = sampleOffset;
        event.aftertouch.channel = channel;
        event.aftertouch.note = bytes[1];
        event.aftertouch.pressure = normalizeMidi7Bit(bytes[2]);
        return event;
      }

    case 0xB0:
      if (bytes.size() < 3)
        return std::nullopt;
      return MidiEvent::controlChange(channel, bytes[1], normalizeMidi7Bit(bytes[2]), sampleOffset);

    case 0xD0:
      if (bytes.size() < 2)
        return std::nullopt;
      {
        MidiEvent event;
        event.type = MidiEvent::Type::ChannelPressure;
        event.sampleOffset = sampleOffset;
        event.channelPressure.channel = channel;
        event.channelPressure.pressure = normalizeMidi7Bit(bytes[1]);
        return event;
      }

    case 0xE0:
      if (bytes.size() < 3)
        return std::nullopt;
      return MidiEvent::pitchBendEvent(channel, normalizePitchBend(bytes[1], bytes[2]), sampleOffset);

    default:
      return std::nullopt;
  }
}

} // namespace mplug::max
