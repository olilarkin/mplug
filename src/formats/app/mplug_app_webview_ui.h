#pragma once

#include <mplug/mplug_plugin.h>

#include <choc/text/choc_HTML.h>

#include <sstream>
#include <string>

namespace mplug::app
{

template<Plugin PluginType>
std::string formatParameterValue(const ParameterInfo& info, double value)
{
  // Check for enumerated value strings first
  if (info.hasValueStrings())
  {
    auto valueString = info.getValueString(value);
    if (!valueString.empty())
      return std::string(valueString);
  }

  std::ostringstream ss;
  ss.precision(2);
  ss << std::fixed;

  switch (info.unit)
  {
    case ParameterUnit::Decibels:
      ss << value << " dB";
      break;
    case ParameterUnit::Percent:
      ss << value << "%";
      break;
    case ParameterUnit::Hertz:
      if (value >= 1000.0)
        ss << (value / 1000.0) << " kHz";
      else
        ss << value << " Hz";
      break;
    case ParameterUnit::Milliseconds:
      ss << value << " ms";
      break;
    case ParameterUnit::Seconds:
      ss << value << " s";
      break;
    case ParameterUnit::Samples:
      ss.precision(0);
      ss << value << " smp";
      break;
    case ParameterUnit::Semitones:
      ss << value << " st";
      break;
    case ParameterUnit::Cents:
      ss.precision(0);
      ss << value << " ct";
      break;
    case ParameterUnit::Octaves:
      ss << value << " oct";
      break;
    case ParameterUnit::Pan:
      if (value < 0)
        ss << (-value * 100.0) << "% L";
      else if (value > 0)
        ss << (value * 100.0) << "% R";
      else
        ss << "C";
      break;
    case ParameterUnit::Ratio:
      ss << value << ":1";
      break;
    default:
      ss << value;
      break;
  }

  return ss.str();
}

template<Plugin PluginType>
std::string generateAutoUI()
{
  choc::html::HTMLElement html("html");

  auto& head = html.addChild("head");
  head.addChild("meta").setProperty("charset", "UTF-8");
  head.addChild("title").addContent(std::string(PluginType::name()));
  head.addChild("style").addRawContent(R"(
    * {
      box-sizing: border-box;
    }
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
      background: linear-gradient(135deg, #1a1a2e 0%, #16213e 100%);
      color: #e0e0e0;
      margin: 0;
      padding: 24px;
      min-height: 100vh;
      -webkit-user-select: none;
      user-select: none;
      cursor: default;
    }
    h1 {
      font-size: 20px;
      font-weight: 600;
      margin: 0 0 24px 0;
      color: #fff;
    }
    .parameters {
      display: flex;
      flex-direction: column;
      gap: 12px;
    }
    .parameter {
      background: rgba(255, 255, 255, 0.05);
      padding: 14px 16px;
      border-radius: 10px;
      border: 1px solid rgba(255, 255, 255, 0.08);
    }
    .param-name {
      font-size: 13px;
      font-weight: 500;
      margin-bottom: 10px;
      color: #a0a0a0;
    }
    .param-row {
      display: flex;
      align-items: center;
      gap: 16px;
    }
    input[type="range"] {
      flex: 1;
      height: 6px;
      -webkit-appearance: none;
      appearance: none;
      background: rgba(255, 255, 255, 0.15);
      border-radius: 3px;
      outline: none;
    }
    input[type="range"]::-webkit-slider-thumb {
      -webkit-appearance: none;
      appearance: none;
      width: 18px;
      height: 18px;
      border-radius: 50%;
      background: #4a9eff;
      cursor: pointer;
      box-shadow: 0 2px 6px rgba(74, 158, 255, 0.4);
      transition: transform 0.1s ease;
    }
    input[type="range"]::-webkit-slider-thumb:hover {
      transform: scale(1.1);
    }
    input[type="range"]::-webkit-slider-thumb:active {
      transform: scale(0.95);
    }
    .param-value {
      min-width: 80px;
      text-align: right;
      font-family: 'SF Mono', Menlo, Monaco, Consolas, monospace;
      font-size: 13px;
      color: #fff;
    }

    /* Custom Dropdown Styles */
    .dropdown {
      position: relative;
      flex: 1;
    }
    .dropdown-selected {
      display: flex;
      align-items: center;
      justify-content: space-between;
      padding: 10px 14px;
      background: rgba(255, 255, 255, 0.1);
      border: 1px solid rgba(255, 255, 255, 0.15);
      border-radius: 8px;
      cursor: pointer;
      transition: all 0.15s ease;
      font-size: 14px;
      color: #fff;
    }
    .dropdown-selected:hover {
      background: rgba(255, 255, 255, 0.15);
      border-color: rgba(255, 255, 255, 0.25);
    }
    .dropdown.open .dropdown-selected {
      background: rgba(255, 255, 255, 0.15);
      border-color: #4a9eff;
      border-bottom-left-radius: 0;
      border-bottom-right-radius: 0;
    }
    .dropdown-arrow {
      width: 0;
      height: 0;
      border-left: 5px solid transparent;
      border-right: 5px solid transparent;
      border-top: 5px solid #a0a0a0;
      transition: transform 0.15s ease;
    }
    .dropdown.open .dropdown-arrow {
      transform: rotate(180deg);
    }
    .dropdown-menu {
      position: absolute;
      top: 100%;
      left: 0;
      right: 0;
      background: #252540;
      border: 1px solid #4a9eff;
      border-top: none;
      border-bottom-left-radius: 8px;
      border-bottom-right-radius: 8px;
      max-height: 0;
      overflow: hidden;
      opacity: 0;
      transition: all 0.15s ease;
      z-index: 100;
    }
    .dropdown.open .dropdown-menu {
      max-height: 300px;
      opacity: 1;
      overflow-y: auto;
    }
    .dropdown-option {
      padding: 10px 14px;
      cursor: pointer;
      transition: background 0.1s ease;
      font-size: 14px;
    }
    .dropdown-option:hover {
      background: rgba(74, 158, 255, 0.2);
    }
    .dropdown-option.selected {
      background: rgba(74, 158, 255, 0.3);
      color: #4a9eff;
    }
    .dropdown-option:last-child {
      border-bottom-left-radius: 7px;
      border-bottom-right-radius: 7px;
    }
  )");

  auto& body = html.addChild("body");
  body.addChild("h1").addContent(std::string(PluginType::name()));

  auto& container = body.addDiv("parameters");

  // Generate controls for each parameter
  for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
  {
    auto info = PluginType::parameterInfo(i);

    // Skip hidden parameters
    if (info.isHidden())
    {
      continue;
    }

    auto& param = container.addDiv("parameter");
    param.addDiv("param-name").addContent(std::string(info.name));

    auto& row = param.addDiv("param-row");

    // Use dropdown for parameters with value strings, slider for others
    if (info.hasValueStrings())
    {
      auto& dropdown = row.addDiv("dropdown");
      dropdown.setID("dropdown_" + std::to_string(i));

      auto& selected = dropdown.addDiv("dropdown-selected");
      selected.setProperty("onclick", "toggleDropdown(" + std::to_string(i) + ")");

      auto& selectedText = selected.addSpan("");
      selectedText.setID("dropdown_text_" + std::to_string(i));
      selectedText.addContent(std::string(info.getValueString(info.defaultValue)));

      selected.addDiv("dropdown-arrow");

      auto& menu = dropdown.addDiv("dropdown-menu");
      menu.setID("dropdown_menu_" + std::to_string(i));

      // Add options
      auto defaultIndex = static_cast<std::size_t>(info.defaultValue - info.minValue);
      for (std::size_t j = 0; j < info.valueStringCount; ++j)
      {
        auto& option = menu.addDiv(j == defaultIndex ? "dropdown-option selected" : "dropdown-option");
        option.setProperty("data-value", std::to_string(info.minValue + static_cast<double>(j)));
        option.setProperty("onclick", "selectOption(" + std::to_string(i) + ", " +
                                          std::to_string(info.minValue + static_cast<double>(j)) + ", this)");
        option.addContent(std::string(info.valueStrings[j]));
      }

      // Hidden input to store value (for updateDisplay compatibility)
      auto& hiddenInput = row.addChild("input");
      hiddenInput.setProperty("type", "hidden");
      hiddenInput.setProperty("id", "param_" + std::to_string(i));
      hiddenInput.setProperty("value", std::to_string(info.defaultValue));
    }
    else
    {
      // Standard slider
      auto& slider = row.addChild("input");
      slider.setProperty("type", "range");
      slider.setProperty("id", "param_" + std::to_string(i));
      slider.setProperty("min", std::to_string(info.minValue));
      slider.setProperty("max", std::to_string(info.maxValue));
      slider.setProperty("value", std::to_string(info.defaultValue));
      slider.setProperty("step", info.isStepped() ? "1" : "any");
      slider.setProperty("oninput", "onParamChange(" + std::to_string(i) + ", this.value)");

      auto& valueDisplay = row.addSpan("param-value");
      valueDisplay.setID("value_" + std::to_string(i));
      valueDisplay.addContent(formatParameterValue<PluginType>(info, info.defaultValue));
    }
  }

  // Build parameter info JSON for JavaScript formatting
  std::ostringstream paramInfoScript;
  paramInfoScript << "const paramInfo = {\n";
  for (std::size_t i = 0; i < PluginType::parameterCount(); ++i)
  {
    auto info = PluginType::parameterInfo(i);
    if (info.isHidden())
      continue;

    const char* unitStr = "";
    switch (info.unit)
    {
      case ParameterUnit::Decibels: unitStr = "dB"; break;
      case ParameterUnit::Percent: unitStr = "%"; break;
      case ParameterUnit::Hertz: unitStr = "Hz"; break;
      case ParameterUnit::Milliseconds: unitStr = "ms"; break;
      case ParameterUnit::Seconds: unitStr = "s"; break;
      case ParameterUnit::Semitones: unitStr = "st"; break;
      case ParameterUnit::Cents: unitStr = "ct"; break;
      case ParameterUnit::Octaves: unitStr = "oct"; break;
      case ParameterUnit::Pan: unitStr = "pan"; break;
      case ParameterUnit::Ratio: unitStr = "ratio"; break;
      default: unitStr = ""; break;
    }

    // Build value strings array if present
    std::string valueStringsJson = "null";
    if (info.hasValueStrings())
    {
      std::ostringstream vs;
      vs << "[";
      for (std::size_t j = 0; j < info.valueStringCount; ++j)
      {
        if (j > 0)
          vs << ", ";
        vs << "'" << info.valueStrings[j] << "'";
      }
      vs << "]";
      valueStringsJson = vs.str();
    }

    paramInfoScript << "  " << i << ": { unit: '" << unitStr << "', min: " << info.minValue
                    << ", valueStrings: " << valueStringsJson << " },\n";
  }
  paramInfoScript << "};\n";

  // JavaScript for parameter handling
  body.addChild("script").addRawContent(paramInfoScript.str() + R"(
    let openDropdown = null;

    function onParamChange(index, value) {
      const numValue = parseFloat(value);
      setParameter(index, numValue);
      // Update local display immediately for responsiveness
      const display = document.getElementById('value_' + index);
      if (display) {
        display.textContent = formatValue(index, numValue);
      }
    }

    function toggleDropdown(index) {
      const dropdown = document.getElementById('dropdown_' + index);
      const isOpen = dropdown.classList.contains('open');

      // Close any open dropdown
      if (openDropdown && openDropdown !== dropdown) {
        openDropdown.classList.remove('open');
      }

      if (isOpen) {
        dropdown.classList.remove('open');
        openDropdown = null;
      } else {
        dropdown.classList.add('open');
        openDropdown = dropdown;
      }
    }

    function selectOption(index, value, element) {
      const dropdown = document.getElementById('dropdown_' + index);
      const textEl = document.getElementById('dropdown_text_' + index);
      const hiddenInput = document.getElementById('param_' + index);

      // Update selected state
      const options = dropdown.querySelectorAll('.dropdown-option');
      options.forEach(opt => opt.classList.remove('selected'));
      element.classList.add('selected');

      // Update display text
      textEl.textContent = element.textContent;

      // Update hidden input
      hiddenInput.value = value;

      // Close dropdown
      dropdown.classList.remove('open');
      openDropdown = null;

      // Send parameter change
      setParameter(index, value);
    }

    // Close dropdown when clicking outside
    document.addEventListener('click', function(e) {
      if (openDropdown && !openDropdown.contains(e.target)) {
        openDropdown.classList.remove('open');
        openDropdown = null;
      }
    });

    function updateDisplay(index, value, formatted) {
      const info = paramInfo[index];

      // Handle dropdown parameters
      if (info && info.valueStrings) {
        const dropdown = document.getElementById('dropdown_' + index);
        const textEl = document.getElementById('dropdown_text_' + index);
        const hiddenInput = document.getElementById('param_' + index);

        if (textEl) textEl.textContent = formatted;
        if (hiddenInput) hiddenInput.value = value;

        // Update selected state in menu
        if (dropdown) {
          const idx = Math.round(value - info.min);
          const options = dropdown.querySelectorAll('.dropdown-option');
          options.forEach((opt, i) => {
            opt.classList.toggle('selected', i === idx);
          });
        }
        return;
      }

      // Handle slider parameters
      const slider = document.getElementById('param_' + index);
      const display = document.getElementById('value_' + index);
      if (slider) slider.value = value;
      if (display) display.textContent = formatted;
    }

    function formatValue(index, value) {
      const info = paramInfo[index];
      if (!info) return value.toFixed(2);

      // Check for value strings first (enumerated parameters)
      if (info.valueStrings) {
        const idx = Math.round(value - info.min);
        if (idx >= 0 && idx < info.valueStrings.length) {
          return info.valueStrings[idx];
        }
      }

      const unit = info.unit;
      switch (unit) {
        case 'dB': return value.toFixed(2) + ' dB';
        case '%': return value.toFixed(2) + '%';
        case 'Hz':
          if (value >= 1000) return (value / 1000).toFixed(2) + ' kHz';
          return value.toFixed(2) + ' Hz';
        case 'ms': return value.toFixed(2) + ' ms';
        case 's': return value.toFixed(2) + ' s';
        case 'st': return value.toFixed(2) + ' st';
        case 'ct': return value.toFixed(0) + ' ct';
        case 'oct': return value.toFixed(2) + ' oct';
        case 'pan':
          if (value < 0) return (-value * 100).toFixed(2) + '% L';
          if (value > 0) return (value * 100).toFixed(2) + '% R';
          return 'C';
        case 'ratio': return value.toFixed(2) + ':1';
        default: return value.toFixed(2);
      }
    }
  )");

  return html.toDocument(true);
}

} // namespace mplug::app
