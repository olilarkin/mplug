// Faust UI Metadata Parsing Implementation

#include <mplug/faust/FaustUIMetadata.h>

#include <algorithm>
#include <cctype>

namespace mplug
{
namespace faust
{

// GroupBox implementation
GroupBox::GroupBox(GroupMetadata g) : group(std::make_unique<GroupMetadata>(std::move(g)))
{
}

GroupBox::GroupBox(const GroupBox& other)
{
  if (other.group)
  {
    group = std::make_unique<GroupMetadata>(*other.group);
  }
}

GroupBox& GroupBox::operator=(const GroupBox& other)
{
  if (this != &other)
  {
    if (other.group)
    {
      group = std::make_unique<GroupMetadata>(*other.group);
    }
    else
    {
      group.reset();
    }
  }
  return *this;
}

// GroupMetadata::addGroup implementation
void GroupMetadata::addGroup(GroupMetadata group)
{
  children.push_back(GroupBox(std::move(group)));
}

// Helper to parse menu items from style string
// Format: menu{'Label1':value1;'Label2':value2} or radio{...}
static void parseMenuItemsImpl(const std::string& styleStr, std::vector<MenuItem>& menuItems)
{
  // Find the opening brace
  auto braceStart = styleStr.find('{');
  auto braceEnd = styleStr.rfind('}');

  if (braceStart == std::string::npos || braceEnd == std::string::npos || braceEnd <= braceStart)
  {
    return;
  }

  std::string content = styleStr.substr(braceStart + 1, braceEnd - braceStart - 1);

  // Parse items separated by semicolons
  // Format: 'Label':value or "Label":value
  std::size_t pos = 0;
  while (pos < content.length())
  {
    // Skip whitespace
    while (pos < content.length() && std::isspace(static_cast<unsigned char>(content[pos])))
    {
      pos++;
    }

    if (pos >= content.length())
    {
      break;
    }

    // Find label - starts with ' or "
    char quote = content[pos];
    if (quote != '\'' && quote != '"')
    {
      // Try to find next semicolon and skip
      auto nextSemi = content.find(';', pos);
      pos = (nextSemi == std::string::npos) ? content.length() : nextSemi + 1;
      continue;
    }

    pos++;  // Skip opening quote
    auto labelEnd = content.find(quote, pos);
    if (labelEnd == std::string::npos)
    {
      break;
    }

    std::string label = content.substr(pos, labelEnd - pos);
    pos = labelEnd + 1;

    // Find colon
    auto colonPos = content.find(':', pos);
    if (colonPos == std::string::npos)
    {
      break;
    }

    pos = colonPos + 1;

    // Skip whitespace
    while (pos < content.length() && std::isspace(static_cast<unsigned char>(content[pos])))
    {
      pos++;
    }

    // Parse value (number)
    std::string valueStr;
    while (pos < content.length() && (std::isdigit(static_cast<unsigned char>(content[pos])) || content[pos] == '.' || content[pos] == '-'))
    {
      valueStr += content[pos++];
    }

    if (!valueStr.empty())
    {
      MenuItem item;
      item.label = label;
      item.value = std::stof(valueStr);
      menuItems.push_back(item);
    }

    // Find next semicolon
    auto nextSemi = content.find(';', pos);
    pos = (nextSemi == std::string::npos) ? content.length() : nextSemi + 1;
  }
}

void parseStyleMetadata(const std::string& styleStr, WidgetStyle& style, std::vector<MenuItem>& menuItems)
{
  menuItems.clear();

  if (styleStr.empty())
  {
    style = WidgetStyle::Slider;
    return;
  }

  // Check for simple style names
  std::string lowerStyle = styleStr;
  std::transform(lowerStyle.begin(), lowerStyle.end(), lowerStyle.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  if (lowerStyle == "knob")
  {
    style = WidgetStyle::Knob;
    return;
  }

  if (lowerStyle == "nentry" || lowerStyle == "numeric")
  {
    style = WidgetStyle::Numeric;
    return;
  }

  // Check for menu style: menu{'Label1':value1;'Label2':value2}
  if (lowerStyle.substr(0, 4) == "menu")
  {
    style = WidgetStyle::Menu;
    parseMenuItemsImpl(styleStr, menuItems);
    return;
  }

  // Check for radio style: radio{'Label1':value1;'Label2':value2}
  if (lowerStyle.substr(0, 5) == "radio")
  {
    style = WidgetStyle::Radio;
    parseMenuItemsImpl(styleStr, menuItems);
    return;
  }

  // Default to slider
  style = WidgetStyle::Slider;
}

ScaleType parseScaleMetadata(const std::string& scaleStr)
{
  std::string lowerScale = scaleStr;
  std::transform(lowerScale.begin(), lowerScale.end(), lowerScale.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  if (lowerScale == "log" || lowerScale == "logarithmic")
  {
    return ScaleType::Logarithmic;
  }

  if (lowerScale == "exp" || lowerScale == "exponential")
  {
    return ScaleType::Exponential;
  }

  return ScaleType::Linear;
}

std::string extractCleanLabel(const std::string& rawLabel)
{
  std::string result;
  result.reserve(rawLabel.size());

  bool inBracket = false;
  bool foundText = false;

  for (char c : rawLabel)
  {
    if (c == '[')
    {
      inBracket = true;
      continue;
    }

    if (c == ']')
    {
      inBracket = false;
      continue;
    }

    if (!inBracket)
    {
      // Skip leading whitespace
      if (!foundText && std::isspace(static_cast<unsigned char>(c)))
      {
        continue;
      }
      foundText = true;
      result += c;
    }
  }

  // Trim trailing whitespace
  while (!result.empty() && std::isspace(static_cast<unsigned char>(result.back())))
  {
    result.pop_back();
  }

  return result;
}

std::string buildPath(const std::vector<std::string>& groupStack, const std::string& paramLabel)
{
  std::string path = "/";

  for (const auto& group : groupStack)
  {
    if (!group.empty())
    {
      path += group + "/";
    }
  }

  path += extractCleanLabel(paramLabel);
  return path;
}

} // namespace faust
} // namespace mplug
