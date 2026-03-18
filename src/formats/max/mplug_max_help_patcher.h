#pragma once

#include "mplug_max_support.h"

#include <mplug/mplug_parameter_format.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace mplug::max
{

inline std::string escapeMaxJsonString(std::string_view text)
{
  std::string escaped;
  escaped.reserve(text.size() + 8);

  for (char ch : text)
  {
    switch (ch)
    {
      case '\\': escaped += "\\\\"; break;
      case '"': escaped += "\\\""; break;
      case '\n': escaped += "\\n"; break;
      case '\r': escaped += "\\r"; break;
      case '\t': escaped += "\\t"; break;
      default: escaped.push_back(ch); break;
    }
  }

  return escaped;
}

inline std::string formatHelpParameterValue(const ParameterInfo& info, double value)
{
  if (info.hasValueStrings())
  {
    if (const auto label = info.getValueString(value); !label.empty())
      return std::string(label);
  }

  std::array<char, 64> buffer{};
  if (formatParameterValue(value, info.unit, buffer.data(), buffer.size()) > 0)
    return std::string(buffer.data());

  std::ostringstream stream;
  stream << value;
  return stream.str();
}

inline std::string makeHelpParameterSummary(const ParameterInfo& info)
{
  std::string summary = formatHelpParameterValue(info, info.minValue);
  summary += " to ";
  summary += formatHelpParameterValue(info, info.maxValue);
  summary += ", default ";
  summary += formatHelpParameterValue(info, info.defaultValue);

  if (info.isStepped())
    summary += ", stepped";
  if (info.isReadOnly())
    summary += ", read-only";

  return summary;
}

template<Plugin PluginType>
std::string buildHelpPatcherJson(std::string_view objectName)
{
  struct VisibleParameter
  {
    std::string attributeName;
    std::string summary;
  };

  std::vector<VisibleParameter> visibleParameters;
  visibleParameters.reserve(PluginType::parameterCount());

  for (const auto& binding : buildParameterBindings<PluginType>())
  {
    if (binding.info.isHidden())
      continue;

    visibleParameters.push_back(VisibleParameter{
      .attributeName = binding.attributeName,
      .summary = makeHelpParameterSummary(binding.info)
    });
  }

  constexpr double patcherWidth = 1000.0;
  constexpr double baseHeight = 220.0;
  constexpr double rowHeight = 34.0;
  const double patcherHeight = std::max(baseHeight, 180.0 + visibleParameters.size() * rowHeight);

  std::ostringstream json;
  json << "{\n";
  json << "    \"patcher\": {\n";
  json << "        \"fileversion\": 1,\n";
  json << "        \"appversion\": {\n";
  json << "            \"major\": 9,\n";
  json << "            \"minor\": 1,\n";
  json << "            \"revision\": 0,\n";
  json << "            \"architecture\": \"x64\",\n";
  json << "            \"modernui\": 1\n";
  json << "        },\n";
  json << "        \"classnamespace\": \"box\",\n";
  json << "        \"rect\": [ 59.0, 125.0, " << patcherWidth << ", " << patcherHeight << " ],\n";
  json << "        \"boxes\": [\n";

  int nextId = 1;
  const auto titleId = std::string("obj-") + std::to_string(nextId++);
  const auto objectId = std::string("obj-") + std::to_string(nextId++);

  json << "            {\n";
  json << "                \"box\": {\n";
  json << "                    \"id\": \"" << titleId << "\",\n";
  json << "                    \"maxclass\": \"comment\",\n";
  json << "                    \"numinlets\": 1,\n";
  json << "                    \"numoutlets\": 0,\n";
  json << "                    \"patching_rect\": [ 40.0, 24.0, 460.0, 20.0 ],\n";
  json << "                    \"text\": \"Auto-generated help for " << escapeMaxJsonString(objectName) << "\"\n";
  json << "                }\n";
  json << "            },\n";

  json << "            {\n";
  json << "                \"box\": {\n";
  json << "                    \"id\": \"" << objectId << "\",\n";
  json << "                    \"maxclass\": \"newobj\",\n";
  json << "                    \"numinlets\": 0,\n";
  json << "                    \"numoutlets\": 0,\n";
  json << "                    \"patching_rect\": [ 40.0, 60.0, 160.0, 22.0 ],\n";
  json << "                    \"text\": \"" << escapeMaxJsonString(objectName) << "\"\n";
  json << "                }\n";
  json << "            }";

  if (!visibleParameters.empty())
    json << ",\n";
  else
    json << "\n";

  std::vector<std::string> attrUiIds;
  attrUiIds.reserve(visibleParameters.size());

  for (std::size_t index = 0; index < visibleParameters.size(); ++index)
  {
    const auto attrId = std::string("obj-") + std::to_string(nextId++);
    const auto commentId = std::string("obj-") + std::to_string(nextId++);
    const double y = 112.0 + static_cast<double>(index) * rowHeight;

    attrUiIds.push_back(attrId);

    json << "            {\n";
    json << "                \"box\": {\n";
    json << "                    \"attr\": \"" << escapeMaxJsonString(visibleParameters[index].attributeName) << "\",\n";
    json << "                    \"fontface\": 0,\n";
    json << "                    \"fontname\": \"Arial\",\n";
    json << "                    \"fontsize\": 13.0,\n";
    json << "                    \"id\": \"" << attrId << "\",\n";
    json << "                    \"maxclass\": \"attrui\",\n";
    json << "                    \"numinlets\": 1,\n";
    json << "                    \"numoutlets\": 1,\n";
    json << "                    \"outlettype\": [ \"\" ],\n";
    json << "                    \"patching_rect\": [ 40.0, " << y << ", 220.0, 22.0 ],\n";
    json << "                    \"style\": \"\"\n";
    json << "                }\n";
    json << "            },\n";

    json << "            {\n";
    json << "                \"box\": {\n";
    json << "                    \"id\": \"" << commentId << "\",\n";
    json << "                    \"maxclass\": \"comment\",\n";
    json << "                    \"numinlets\": 1,\n";
    json << "                    \"numoutlets\": 0,\n";
    json << "                    \"patching_rect\": [ 280.0, " << y << ", 640.0, 20.0 ],\n";
    json << "                    \"text\": \"" << escapeMaxJsonString(visibleParameters[index].summary) << "\"\n";
    json << "                }\n";
    json << "            }";

    if (index + 1 < visibleParameters.size())
      json << ",\n";
    else
      json << "\n";
  }

  if (visibleParameters.empty())
  {
    const auto commentId = std::string("obj-") + std::to_string(nextId++);
    json << "            {\n";
    json << "                \"box\": {\n";
    json << "                    \"id\": \"" << commentId << "\",\n";
    json << "                    \"maxclass\": \"comment\",\n";
    json << "                    \"numinlets\": 1,\n";
    json << "                    \"numoutlets\": 0,\n";
    json << "                    \"patching_rect\": [ 40.0, 112.0, 480.0, 20.0 ],\n";
    json << "                    \"text\": \"This object exposes no public Max attributes.\"\n";
    json << "                }\n";
    json << "            }\n";
  }

  json << "        ],\n";
  json << "        \"lines\": [\n";

  for (std::size_t index = 0; index < attrUiIds.size(); ++index)
  {
    json << "            {\n";
    json << "                \"patchline\": {\n";
    json << "                    \"source\": [ \"" << attrUiIds[index] << "\", 0 ],\n";
    json << "                    \"destination\": [ \"" << objectId << "\", 0 ]\n";
    json << "                }\n";
    json << "            }";

    if (index + 1 < attrUiIds.size())
      json << ",\n";
    else
      json << "\n";
  }

  json << "        ],\n";
  json << "        \"autosave\": 0\n";
  json << "    }\n";
  json << "}\n";

  return json.str();
}

template<Plugin PluginType>
void writeHelpPatcherJson(std::ostream& output, std::string_view objectName)
{
  output << buildHelpPatcherJson<PluginType>(objectName);
}

} // namespace mplug::max
