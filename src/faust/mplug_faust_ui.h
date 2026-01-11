#pragma once

// MPlug Faust UI Callback Implementation
//
// Implements Faust's UI interface to extract parameter information
// from a Faust DSP and map it to mPlug's parameter system.

#include <mplug/mplug_faust.h>

#include <faust/gui/UI.h>
#include <faust/gui/meta.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <stack>
#include <string>
#include <vector>

namespace mplug::faust
{

// UI callback that collects parameter information from Faust DSP
class MPlugFaustUI : public UI
{
public:
  MPlugFaustUI() = default;
  ~MPlugFaustUI() override = default;

  // Get collected parameters
  const std::vector<ParameterMapping>& getParameters() const { return mParameters; }

  // Get collected bargraphs (read-only output meters)
  const std::vector<ParameterMapping>& getBargraphs() const { return mBargraphs; }

  // UI layout callbacks
  void openTabBox(const char* label) override
  {
    pushGroup(label);
  }

  void openHorizontalBox(const char* label) override
  {
    pushGroup(label);
  }

  void openVerticalBox(const char* label) override
  {
    pushGroup(label);
  }

  void closeBox() override
  {
    if (! mGroupStack.empty())
    {
      mGroupStack.pop();
    }
  }

  // Active widgets (input parameters)
  void addButton(const char* label, FAUSTFLOAT* zone) override
  {
    addParameter(label, zone, 0.0f, 0.0f, 1.0f, 1.0f, true);
  }

  void addCheckButton(const char* label, FAUSTFLOAT* zone) override
  {
    addParameter(label, zone, 0.0f, 0.0f, 1.0f, 1.0f, true);
  }

  void addVerticalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    addParameter(label, zone, init, min, max, step, false);
  }

  void addHorizontalSlider(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    addParameter(label, zone, init, min, max, step, false);
  }

  void addNumEntry(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step) override
  {
    addParameter(label, zone, init, min, max, step, false);
  }

  // Passive widgets (output meters)
  void addHorizontalBargraph(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT min, FAUSTFLOAT max) override
  {
    addBargraph(label, zone, min, max);
  }

  void addVerticalBargraph(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT min, FAUSTFLOAT max) override
  {
    addBargraph(label, zone, min, max);
  }

  // Soundfile (not supported yet)
  void addSoundfile(const char* /*label*/, const char* /*filename*/, Soundfile** /*sf_zone*/) override
  {
    // Not implemented
  }

  // Metadata declaration
  void declare(FAUSTFLOAT* zone, const char* key, const char* value) override
  {
    if (zone == nullptr)
    {
      return;  // Global metadata, not per-parameter
    }

    std::string keyStr(key);
    std::string valueStr(value);

    if (keyStr == "unit")
    {
      mZoneMetadata[zone].unit = parseUnit(valueStr);
    }
    else if (keyStr == "tooltip")
    {
      mZoneMetadata[zone].tooltip = valueStr;
    }
    else if (keyStr == "hidden" && valueStr == "1")
    {
      mZoneMetadata[zone].hidden = true;
    }
    else if (keyStr == "style")
    {
      mZoneMetadata[zone].style = valueStr;
    }
  }

private:
  struct ZoneMetadata
  {
    ParameterUnit unit = ParameterUnit::Generic;
    std::string tooltip;
    std::string style;
    bool hidden = false;
  };

  std::vector<ParameterMapping> mParameters;
  std::vector<ParameterMapping> mBargraphs;
  std::stack<std::string> mGroupStack;
  std::map<FAUSTFLOAT*, ZoneMetadata> mZoneMetadata;

  void pushGroup(const char* label)
  {
    if (label && label[0] != '\0')
    {
      mGroupStack.push(label);
    }
    else
    {
      mGroupStack.push("");
    }
  }

  std::string getCurrentGroup() const
  {
    if (mGroupStack.empty())
    {
      return "";
    }

    std::string group;
    std::stack<std::string> temp = mGroupStack;
    std::vector<std::string> parts;

    while (! temp.empty())
    {
      if (! temp.top().empty())
      {
        parts.push_back(temp.top());
      }
      temp.pop();
    }

    // Reverse to get correct order
    for (auto it = parts.rbegin(); it != parts.rend(); ++it)
    {
      if (! group.empty())
      {
        group += "/";
      }
      group += *it;
    }

    return group;
  }

  // Extract short name from label (strip group prefixes like "/h:[1]group/Name")
  static std::string extractShortName(const char* label)
  {
    std::string name(label);

    // Find last '/' to get the actual parameter name
    auto pos = name.rfind('/');
    if (pos != std::string::npos)
    {
      name = name.substr(pos + 1);
    }

    // Remove any metadata in square brackets at the start
    while (! name.empty() && name[0] == '[')
    {
      auto endBracket = name.find(']');
      if (endBracket != std::string::npos)
      {
        name = name.substr(endBracket + 1);
        // Trim leading whitespace
        while (! name.empty() && name[0] == ' ')
        {
          name = name.substr(1);
        }
      }
      else
      {
        break;
      }
    }

    return name;
  }

  void addParameter(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT init, FAUSTFLOAT min, FAUSTFLOAT max, FAUSTFLOAT step, bool isButton)
  {
    ParameterMapping mapping;

    std::string shortName = extractShortName(label);
    std::string group = getCurrentGroup();

    // Copy name (truncate if too long)
    std::strncpy(mapping.name, shortName.c_str(), kMaxParameterNameLength - 1);
    mapping.name[kMaxParameterNameLength - 1] = '\0';

    std::strncpy(mapping.shortName, shortName.c_str(), kMaxParameterNameLength - 1);
    mapping.shortName[kMaxParameterNameLength - 1] = '\0';

    std::strncpy(mapping.group, group.c_str(), kMaxParameterNameLength - 1);
    mapping.group[kMaxParameterNameLength - 1] = '\0';

    mapping.zone = zone;
    mapping.init = static_cast<double>(init);
    mapping.min = static_cast<double>(min);
    mapping.max = static_cast<double>(max);
    mapping.step = static_cast<double>(step);
    mapping.isButton = isButton;
    mapping.isReadOnly = false;

    // Apply any metadata we collected
    auto metaIt = mZoneMetadata.find(zone);
    if (metaIt != mZoneMetadata.end())
    {
      mapping.unit = metaIt->second.unit;
      if (metaIt->second.hidden)
      {
        mapping.flags = mapping.flags | ParameterFlags::Hidden;
      }
    }

    // Set flags based on type
    if (isButton)
    {
      mapping.flags = mapping.flags | ParameterFlags::Stepped;
    }

    mParameters.push_back(mapping);
  }

  void addBargraph(const char* label, FAUSTFLOAT* zone, FAUSTFLOAT min, FAUSTFLOAT max)
  {
    ParameterMapping mapping;

    std::string shortName = extractShortName(label);
    std::string group = getCurrentGroup();

    std::strncpy(mapping.name, shortName.c_str(), kMaxParameterNameLength - 1);
    mapping.name[kMaxParameterNameLength - 1] = '\0';

    std::strncpy(mapping.shortName, shortName.c_str(), kMaxParameterNameLength - 1);
    mapping.shortName[kMaxParameterNameLength - 1] = '\0';

    std::strncpy(mapping.group, group.c_str(), kMaxParameterNameLength - 1);
    mapping.group[kMaxParameterNameLength - 1] = '\0';

    mapping.zone = zone;
    mapping.init = static_cast<double>(min);
    mapping.min = static_cast<double>(min);
    mapping.max = static_cast<double>(max);
    mapping.step = 0.0;
    mapping.isButton = false;
    mapping.isReadOnly = true;
    mapping.flags = ParameterFlags::ReadOnly;

    mBargraphs.push_back(mapping);
  }

  static ParameterUnit parseUnit(const std::string& unit)
  {
    // Common Faust unit strings
    if (unit == "dB" || unit == "db")
    {
      return ParameterUnit::Decibels;
    }
    if (unit == "%" || unit == "percent")
    {
      return ParameterUnit::Percent;
    }
    if (unit == "Hz" || unit == "hz" || unit == "Hertz")
    {
      return ParameterUnit::Hertz;
    }
    if (unit == "ms" || unit == "milliseconds")
    {
      return ParameterUnit::Milliseconds;
    }
    if (unit == "s" || unit == "sec" || unit == "seconds")
    {
      return ParameterUnit::Seconds;
    }
    if (unit == "samples")
    {
      return ParameterUnit::Samples;
    }
    if (unit == "semitones" || unit == "st")
    {
      return ParameterUnit::Semitones;
    }
    if (unit == "cents")
    {
      return ParameterUnit::Cents;
    }
    if (unit == "octaves" || unit == "oct")
    {
      return ParameterUnit::Octaves;
    }

    return ParameterUnit::Generic;
  }
};

// Meta callback that collects DSP metadata
class MPlugFaustMeta : public Meta
{
public:
  void declare(const char* key, const char* value) override
  {
    std::string keyStr(key);
    if (keyStr == "name")
    {
      mName = value;
    }
    else if (keyStr == "author")
    {
      mAuthor = value;
    }
    else if (keyStr == "version")
    {
      mVersion = value;
    }
    else if (keyStr == "description")
    {
      mDescription = value;
    }
  }

  const std::string& getName() const { return mName; }
  const std::string& getAuthor() const { return mAuthor; }
  const std::string& getVersion() const { return mVersion; }
  const std::string& getDescription() const { return mDescription; }

private:
  std::string mName;
  std::string mAuthor;
  std::string mVersion;
  std::string mDescription;
};

} // namespace mplug::faust
