// Faust WebView UI Generator Implementation

#include <mplug/faust/FaustWebViewUI.h>

#include <cmath>
#include <sstream>

namespace mplug
{
namespace faust
{

namespace
{

// Escape string for safe use in HTML/JavaScript
std::string escapeHTML(const std::string& str)
{
  std::string result;
  result.reserve(str.size());
  for (char c : str)
  {
    switch (c)
    {
      case '<':
        result += "&lt;";
        break;
      case '>':
        result += "&gt;";
        break;
      case '&':
        result += "&amp;";
        break;
      case '"':
        result += "&quot;";
        break;
      case '\'':
        result += "&#39;";
        break;
      default:
        result += c;
    }
  }
  return result;
}

// Generate CSS for the UI
std::string generateCSS(const WebViewUIOptions& options)
{
  std::ostringstream css;
  css << R"(
    :root {
      --bg-color: )" << options.backgroundColor << R"(;
      --surface-color: )" << options.surfaceColor << R"(;
      --border-color: )" << options.borderColor << R"(;
      --text-color: )" << options.textColor << R"(;
      --text-secondary: )" << options.textSecondary << R"(;
      --accent-color: )" << options.accentColor << R"(;
      --accent-hover: )" << options.accentHover << R"(;
      --knob-size: )" << options.knobSize << R"(px;
    }

    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
    }

    html, body {
      overflow: hidden;
    }

    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
      background-color: var(--bg-color);
      color: var(--text-color);
      padding: 16px;
      height: 100vh;
      overflow-y: auto;
      overflow-x: hidden;
    }

    body::-webkit-scrollbar {
      display: none;
    }

    h1 {
      font-size: 20px;
      font-weight: 600;
      margin-bottom: 16px;
      color: var(--text-color);
    }

    .group {
      background-color: var(--surface-color);
      border: 1px solid var(--border-color);
      border-radius: 8px;
      margin-bottom: 12px;
      overflow: hidden;
    }

    .group-header {
      background-color: var(--border-color);
      padding: 8px 14px;
      font-weight: 500;
      font-size: 12px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
      cursor: pointer;
      user-select: none;
    }

    .group-header:hover {
      background-color: #454545;
    }

    .group-content {
      padding: 14px;
      display: flex;
      flex-direction: row;
      flex-wrap: wrap;
      gap: 14px;
      justify-content: flex-start;
      align-items: flex-start;
    }

    .group-content.hgroup {
      flex-wrap: nowrap;
    }

    .group.collapsed .group-content {
      display: none;
    }

    .group-header::before {
      content: '▼';
      margin-right: 8px;
      font-size: 10px;
      display: inline-block;
      transition: transform 0.2s;
    }

    .group.collapsed .group-header::before {
      transform: rotate(-90deg);
    }

    /* Parameter containers */
    .parameter {
      display: flex;
      flex-direction: column;
      align-items: center;
      gap: 6px;
      min-width: 80px;
    }

    .param-label {
      font-size: 11px;
      font-weight: 500;
      text-align: center;
      color: var(--text-secondary);
      max-width: 100%;
      overflow: hidden;
      text-overflow: ellipsis;
      white-space: nowrap;
    }

    .param-value {
      font-size: 11px;
      color: var(--text-color);
      font-family: 'SF Mono', Monaco, monospace;
      text-align: center;
    }

    .param-unit {
      font-size: 10px;
      color: var(--text-secondary);
      margin-left: 2px;
    }

    /* Knob styles */
    .knob-container {
      position: relative;
      width: var(--knob-size);
      height: var(--knob-size);
      cursor: pointer;
    }

    .knob-svg {
      width: 100%;
      height: 100%;
    }

    .knob-bg {
      fill: none;
      stroke: var(--border-color);
      stroke-width: 4;
      stroke-linecap: round;
    }

    .knob-value {
      fill: none;
      stroke: var(--accent-color);
      stroke-width: 4;
      stroke-linecap: round;
      transition: stroke-dashoffset 0.05s;
    }

    .knob-center {
      fill: var(--surface-color);
      stroke: var(--border-color);
      stroke-width: 1;
    }

    .knob-indicator {
      fill: var(--accent-color);
    }

    /* Slider styles */
    .slider-container {
      width: 100%;
      display: flex;
      flex-direction: column;
      gap: 4px;
    }

    input[type="range"] {
      -webkit-appearance: none;
      width: 100%;
      height: 6px;
      background: var(--border-color);
      border-radius: 3px;
      outline: none;
      cursor: pointer;
    }

    input[type="range"]::-webkit-slider-thumb {
      -webkit-appearance: none;
      width: 14px;
      height: 14px;
      background: var(--accent-color);
      border-radius: 50%;
      cursor: pointer;
      transition: background 0.15s, transform 0.1s;
    }

    input[type="range"]::-webkit-slider-thumb:hover {
      background: var(--accent-hover);
      transform: scale(1.1);
    }

    /* Menu/select styles */
    .menu-container {
      width: 100%;
    }

    select {
      width: 100%;
      padding: 6px 10px;
      background-color: var(--border-color);
      color: var(--text-color);
      border: 1px solid var(--border-color);
      border-radius: 4px;
      font-size: 12px;
      cursor: pointer;
      outline: none;
    }

    select:hover {
      border-color: var(--accent-color);
    }

    select:focus {
      border-color: var(--accent-color);
    }

    /* Radio button styles */
    .radio-container {
      display: flex;
      flex-wrap: wrap;
      gap: 4px;
    }

    .radio-option {
      padding: 4px 10px;
      background-color: var(--border-color);
      border: 1px solid transparent;
      border-radius: 4px;
      font-size: 11px;
      cursor: pointer;
      transition: all 0.15s;
    }

    .radio-option:hover {
      border-color: var(--accent-color);
    }

    .radio-option.selected {
      background-color: var(--accent-color);
      color: white;
    }

    /* Button styles */
    .button-param {
      padding: 8px 16px;
      background-color: var(--border-color);
      border: none;
      border-radius: 4px;
      color: var(--text-color);
      font-size: 12px;
      cursor: pointer;
      transition: all 0.15s;
      user-select: none;
    }

    .button-param:hover {
      background-color: #454545;
    }

    .button-param.active {
      background-color: var(--accent-color);
      transform: scale(0.98);
    }

    /* Toggle/checkbox styles */
    .toggle-container {
      position: relative;
      width: 44px;
      height: 24px;
    }

    .toggle-input {
      opacity: 0;
      width: 0;
      height: 0;
    }

    .toggle-slider {
      position: absolute;
      cursor: pointer;
      top: 0;
      left: 0;
      right: 0;
      bottom: 0;
      background-color: var(--border-color);
      transition: 0.3s;
      border-radius: 24px;
    }

    .toggle-slider::before {
      position: absolute;
      content: '';
      height: 18px;
      width: 18px;
      left: 3px;
      bottom: 3px;
      background-color: white;
      transition: 0.3s;
      border-radius: 50%;
    }

    .toggle-input:checked + .toggle-slider {
      background-color: var(--accent-color);
    }

    .toggle-input:checked + .toggle-slider::before {
      transform: translateX(20px);
    }

    /* Error display */
    .error-container {
      background-color: #3a2020;
      border: 1px solid #8b4040;
      border-radius: 8px;
      padding: 14px;
      margin-bottom: 14px;
    }

    .error-title {
      color: #ff6b6b;
      font-weight: 600;
      margin-bottom: 6px;
      font-size: 13px;
    }

    .error-message {
      font-family: 'SF Mono', Monaco, monospace;
      font-size: 11px;
      color: #e0a0a0;
      white-space: pre-wrap;
      word-break: break-word;
    }

    .no-params {
      color: var(--text-secondary);
      text-align: center;
      padding: 30px;
    }

    /* Tooltip */
    [data-tooltip] {
      position: relative;
    }

    [data-tooltip]::after {
      content: attr(data-tooltip);
      position: absolute;
      bottom: 100%;
      left: 50%;
      transform: translateX(-50%);
      padding: 4px 8px;
      background-color: #000;
      color: #fff;
      font-size: 11px;
      border-radius: 4px;
      white-space: nowrap;
      opacity: 0;
      visibility: hidden;
      transition: opacity 0.2s, visibility 0.2s;
      pointer-events: none;
      z-index: 100;
    }

    [data-tooltip]:hover::after {
      opacity: 1;
      visibility: visible;
    }
)";

  // Add keyboard CSS if needed
  if (options.showKeyboard)
  {
    css << R"(
    /* Virtual Keyboard */
    .keyboard-container {
      background-color: var(--surface-color);
      border: 1px solid var(--border-color);
      border-radius: 8px;
      margin-bottom: 14px;
      padding: 14px;
    }

    .keyboard-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 10px;
    }

    .keyboard-title {
      font-weight: 500;
      font-size: 12px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }

    .keyboard-controls {
      display: flex;
      gap: 8px;
      align-items: center;
    }

    .octave-btn {
      padding: 4px 10px;
      background-color: var(--border-color);
      border: none;
      border-radius: 4px;
      color: var(--text-color);
      font-size: 11px;
      cursor: pointer;
    }

    .octave-btn:hover {
      background-color: var(--accent-color);
    }

    .octave-display {
      font-size: 11px;
      color: var(--text-secondary);
      min-width: 55px;
      text-align: center;
    }

    .velocity-container {
      display: flex;
      align-items: center;
      gap: 6px;
    }

    .velocity-label {
      font-size: 11px;
      color: var(--text-secondary);
    }

    .velocity-slider {
      width: 70px;
    }

    .keyboard {
      display: flex;
      position: relative;
      height: 90px;
      user-select: none;
      touch-action: none;
    }

    .white-key {
      flex: 1;
      height: 100%;
      background: linear-gradient(to bottom, #fafafa 0%, #e8e8e8 100%);
      border: 1px solid #bbb;
      border-top: none;
      border-radius: 0 0 4px 4px;
      cursor: pointer;
      position: relative;
      z-index: 1;
      margin-right: -1px;
    }

    .white-key:hover {
      background: linear-gradient(to bottom, #ffffff 0%, #f0f0f0 100%);
    }

    .white-key.active {
      background: linear-gradient(to bottom, #ddd 0%, #ccc 100%);
    }

    .black-key {
      width: 5.5%;
      height: 58%;
      background: linear-gradient(to bottom, #404040 0%, #1a1a1a 100%);
      border-radius: 0 0 3px 3px;
      position: absolute;
      top: 0;
      z-index: 2;
      cursor: pointer;
      box-shadow: 0 2px 3px rgba(0,0,0,0.3);
    }

    .black-key:hover {
      background: linear-gradient(to bottom, #505050 0%, #2a2a2a 100%);
    }

    .black-key.active {
      background: linear-gradient(to bottom, #333 0%, #111 100%);
      height: 56%;
    }

    .key-label {
      position: absolute;
      bottom: 5px;
      left: 50%;
      transform: translateX(-50%);
      font-size: 8px;
      color: #999;
      pointer-events: none;
    }
)";
  }

  return css.str();
}

// Format a parameter value with appropriate precision and unit
std::string formatValue(float value, const ParameterMetadata& param)
{
  std::ostringstream ss;

  // Determine precision based on range and step
  float range = param.max - param.min;
  int precision = 2;
  if (param.step >= 1.0f || range > 100.0f)
  {
    precision = 0;
  }
  else if (param.step >= 0.1f || range > 10.0f)
  {
    precision = 1;
  }

  ss.precision(precision);
  ss << std::fixed << value;

  if (!param.unit.empty())
  {
    ss << " " << param.unit;
  }

  return ss.str();
}

// Generate HTML for a knob widget
std::string generateKnob(const ParameterMetadata& param, int index, int size)
{
  std::ostringstream html;

  // SVG knob with arc
  float cx = static_cast<float>(size) / 2.0f;
  float cy = static_cast<float>(size) / 2.0f;
  float radius = static_cast<float>(size) / 2.0f - 6.0f;
  float circumference = static_cast<float>(2.0 * 3.14159 * radius * 0.75);  // 270 degree arc

  html << "<div class=\"parameter\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << ">\n";
  html << "  <div class=\"knob-container\" id=\"knob_" << index << "\" data-index=\"" << index
       << "\" data-min=\"" << param.min << "\" data-max=\"" << param.max
       << "\" data-value=\"" << param.defaultValue << "\">\n";
  html << "    <svg class=\"knob-svg\" viewBox=\"0 0 " << size << " " << size << "\">\n";
  // Use SVG path for arc to control direction precisely
  // Arc from 135° (7:30) to 45° (4:30) in SVG coords, going clockwise through top
  // SVG Y-axis is inverted: 0°=right, 90°=down, 180°=left, 270°=up
  float startAngle = 135.0f * 3.14159f / 180.0f;   // 7:30 in SVG coords
  float endAngle = 45.0f * 3.14159f / 180.0f;       // 4:30 in SVG coords
  float x1 = cx + radius * std::cos(startAngle);
  float y1 = cy + radius * std::sin(startAngle);
  float x2 = cx + radius * std::cos(endAngle);
  float y2 = cy + radius * std::sin(endAngle);

  // Background arc path (full 270° arc)
  html << "      <path class=\"knob-bg\" d=\"M " << x1 << " " << y1
       << " A " << radius << " " << radius << " 0 1 1 " << x2 << " " << y2 << "\"/>\n";

  // Value arc path (will be updated by JS)
  html << "      <path class=\"knob-value\" id=\"knob_arc_" << index
       << "\" d=\"M " << x1 << " " << y1 << " A " << radius << " " << radius << " 0 0 1 " << x1 << " " << y1 << "\""
       << " data-cx=\"" << cx << "\" data-cy=\"" << cy << "\" data-r=\"" << radius << "\"/>\n";
  html << "      <circle class=\"knob-center\" cx=\"" << cx << "\" cy=\"" << cy << "\" r=\"" << (radius - 8) << "\"/>\n";
  html << "      <circle class=\"knob-indicator\" cx=\"" << cx << "\" cy=\"" << (cy - radius + 10) << "\" r=\"3\"\n"
       << "        id=\"knob_ind_" << index << "\" transform=\"rotate(0, " << cx << ", " << cy << ")\"/>\n";
  html << "    </svg>\n";
  html << "  </div>\n";
  html << "  <span class=\"param-label\">" << escapeHTML(param.label) << "</span>\n";
  html << "  <span class=\"param-value\" id=\"value_" << index << "\">" << formatValue(param.defaultValue, param) << "</span>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for a slider widget
std::string generateSlider(const ParameterMetadata& param, int index)
{
  std::ostringstream html;

  html << "<div class=\"parameter\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << ">\n";
  html << "  <span class=\"param-label\">" << escapeHTML(param.label) << "</span>\n";
  html << "  <div class=\"slider-container\">\n";
  html << "    <input type=\"range\" id=\"param_" << index << "\"\n"
       << "           min=\"" << param.min << "\"\n"
       << "           max=\"" << param.max << "\"\n"
       << "           step=\"" << param.step << "\"\n"
       << "           value=\"" << param.defaultValue << "\"\n"
       << "           oninput=\"onSliderChange(" << index << ", this.value)\">\n";
  html << "  </div>\n";
  html << "  <span class=\"param-value\" id=\"value_" << index << "\">" << formatValue(param.defaultValue, param) << "</span>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for a menu/select widget
std::string generateMenu(const ParameterMetadata& param, int index)
{
  std::ostringstream html;

  html << "<div class=\"parameter\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << ">\n";
  html << "  <span class=\"param-label\">" << escapeHTML(param.label) << "</span>\n";
  html << "  <div class=\"menu-container\">\n";
  html << "    <select id=\"param_" << index << "\" onchange=\"onMenuChange(" << index << ", this.value)\">";

  for (const auto& item : param.menuItems)
  {
    html << "\n      <option value=\"" << item.value << "\"";
    if (std::abs(item.value - param.defaultValue) < 0.001f)
    {
      html << " selected";
    }
    html << ">" << escapeHTML(item.label) << "</option>";
  }

  html << "\n    </select>\n";
  html << "  </div>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for radio buttons
std::string generateRadio(const ParameterMetadata& param, int index)
{
  std::ostringstream html;

  html << "<div class=\"parameter\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << ">\n";
  html << "  <span class=\"param-label\">" << escapeHTML(param.label) << "</span>\n";
  html << "  <div class=\"radio-container\" id=\"radio_" << index << "\" data-index=\"" << index << "\">";

  for (const auto& item : param.menuItems)
  {
    bool selected = std::abs(item.value - param.defaultValue) < 0.001f;
    html << "\n    <span class=\"radio-option" << (selected ? " selected" : "")
         << "\" data-value=\"" << item.value
         << "\" onclick=\"onRadioChange(" << index << ", " << item.value << ")\">"
         << escapeHTML(item.label) << "</span>";
  }

  html << "\n  </div>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for a button
std::string generateButton(const ParameterMetadata& param, int index)
{
  std::ostringstream html;

  html << "<div class=\"parameter\">\n";
  html << "  <button class=\"button-param\" id=\"param_" << index << "\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << "\n          onmousedown=\"onButtonDown(" << index << ")\""
       << "\n          onmouseup=\"onButtonUp(" << index << ")\""
       << "\n          onmouseleave=\"onButtonUp(" << index << ")\">"
       << escapeHTML(param.label) << "</button>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for a toggle/checkbox
std::string generateToggle(const ParameterMetadata& param, int index)
{
  std::ostringstream html;

  bool checked = param.defaultValue > 0.5f;
  html << "<div class=\"parameter\"";
  if (!param.tooltip.empty())
  {
    html << " data-tooltip=\"" << escapeHTML(param.tooltip) << "\"";
  }
  html << ">\n";
  html << "  <span class=\"param-label\">" << escapeHTML(param.label) << "</span>\n";
  html << "  <label class=\"toggle-container\">\n";
  html << "    <input type=\"checkbox\" class=\"toggle-input\" id=\"param_" << index << "\"";
  if (checked)
  {
    html << " checked";
  }
  html << " onchange=\"onToggleChange(" << index << ", this.checked)\">\n";
  html << "    <span class=\"toggle-slider\"></span>\n";
  html << "  </label>\n";
  html << "</div>\n";

  return html.str();
}

// Generate HTML for a single parameter based on its style
std::string generateParameter(const ParameterMetadata& param, int index, const WebViewUIOptions& options)
{
  if (param.hidden)
  {
    return "";
  }

  switch (param.style)
  {
    case WidgetStyle::Knob:
      return generateKnob(param, index, options.knobSize);

    case WidgetStyle::Menu:
      if (!param.menuItems.empty())
      {
        return generateMenu(param, index);
      }
      return generateSlider(param, index);

    case WidgetStyle::Radio:
      if (!param.menuItems.empty() && param.menuItems.size() <= 5)
      {
        return generateRadio(param, index);
      }
      return generateMenu(param, index);  // Fall back to menu for many options

    case WidgetStyle::Button:
      return generateButton(param, index);

    case WidgetStyle::Toggle:
      return generateToggle(param, index);

    case WidgetStyle::Slider:
    case WidgetStyle::Numeric:
    default:
      return generateSlider(param, index);
  }
}

// Recursively generate HTML for groups and parameters
void generateGroupContent(std::ostringstream& html, const GroupMetadata& group, const WebViewUIOptions& options,
                          int depth = 0)
{
  std::string groupClass = "group-content";
  if (group.type == GroupType::Horizontal)
  {
    groupClass += " hgroup";
  }

  html << "<div class=\"" << groupClass << "\">\n";

  for (const auto& element : group.children)
  {
    if (std::holds_alternative<ParameterMetadata>(element))
    {
      const auto& param = std::get<ParameterMetadata>(element);
      html << generateParameter(param, param.index, options);
    }
    else if (std::holds_alternative<GroupBox>(element))
    {
      const auto& box = std::get<GroupBox>(element);
      if (box.group)
      {
        // Nested group
        html << "<div class=\"group\">\n"
             << "  <div class=\"group-header\" onclick=\"toggleGroup(this.parentElement)\">"
             << escapeHTML(box.group->label) << "</div>\n";
        generateGroupContent(html, *box.group, options, depth + 1);
        html << "</div>\n";
      }
    }
  }

  html << "</div>\n";
}

// Generate JavaScript for the UI
std::string generateJavaScript(const WebViewUIOptions& options, bool isPolyphonic)
{
  std::ostringstream js;

  js << R"(
    // Parameter info storage (populated by C++)
    const paramInfo = {};

    // Set parameter info from C++
    function setParamInfo(index, min, max, unit) {
      paramInfo[index] = { min, max, unit };
    }

    // Knob drag handling
    let activeKnob = null;
    let knobStartY = 0;
    let knobStartValue = 0;

    document.addEventListener('mousedown', (e) => {
      const knob = e.target.closest('.knob-container');
      if (knob) {
        e.preventDefault();
        activeKnob = knob;
        knobStartY = e.clientY;
        knobStartValue = parseFloat(knob.dataset.value);
        document.body.style.cursor = 'ns-resize';
      }
    });

    document.addEventListener('mousemove', (e) => {
      if (activeKnob) {
        const index = parseInt(activeKnob.dataset.index);
        const min = parseFloat(activeKnob.dataset.min);
        const max = parseFloat(activeKnob.dataset.max);
        const range = max - min;

        // Calculate new value based on vertical drag
        const delta = (knobStartY - e.clientY) / 150;  // Sensitivity
        let newValue = knobStartValue + delta * range;
        newValue = Math.max(min, Math.min(max, newValue));

        updateKnob(index, newValue, min, max);
        setParameter(index, newValue);
      }
    });

    document.addEventListener('mouseup', () => {
      activeKnob = null;
      document.body.style.cursor = '';
    });

    // Update knob visual
    function updateKnob(index, value, min, max) {
      const knob = document.getElementById('knob_' + index);
      if (!knob) return;

      knob.dataset.value = value;

      // Update arc path
      const arc = document.getElementById('knob_arc_' + index);
      if (arc) {
        const normalized = (value - min) / (max - min);
        const cx = parseFloat(arc.dataset.cx);
        const cy = parseFloat(arc.dataset.cy);
        const r = parseFloat(arc.dataset.r);

        // Arc goes from 135° to current angle in SVG coords, clockwise through top
        // SVG: 0°=right, 90°=down, 135°=7:30, 270°=up, 45°=4:30
        const startAngle = 135 * Math.PI / 180;
        const currentAngle = (135 + normalized * 270) * Math.PI / 180;

        const x1 = cx + r * Math.cos(startAngle);
        const y1 = cy + r * Math.sin(startAngle);
        const x2 = cx + r * Math.cos(currentAngle);
        const y2 = cy + r * Math.sin(currentAngle);

        // Large arc flag: 1 if arc > 180°
        const largeArc = (normalized * 270 > 180) ? 1 : 0;

        if (normalized < 0.01) {
          // Near zero - just hide the arc
          arc.setAttribute('d', '');
        } else {
          arc.setAttribute('d', `M ${x1} ${y1} A ${r} ${r} 0 ${largeArc} 1 ${x2} ${y2}`);
        }
      }

      // Update indicator rotation
      const ind = document.getElementById('knob_ind_' + index);
      if (ind) {
        const normalized = (value - min) / (max - min);
        const angle = -135 + normalized * 270;  // -135 to 135 degrees
        const cx = )" << (options.knobSize / 2) << R"(;
        const cy = )" << (options.knobSize / 2) << R"(;
        ind.setAttribute('transform', `rotate(${angle}, ${cx}, ${cy})`);
      }

      // Update value display
      updateValueDisplay(index, value);
    }

    // Update value display with formatting
    function updateValueDisplay(index, value) {
      const valueEl = document.getElementById('value_' + index);
      if (valueEl) {
        const info = paramInfo[index] || {};
        const precision = Math.abs(value) < 10 ? 2 : (Math.abs(value) < 100 ? 1 : 0);
        let text = value.toFixed(precision);
        if (info.unit) {
          text += ' ' + info.unit;
        }
        valueEl.textContent = text;
      }
    }

    // Slider change handler
    function onSliderChange(index, value) {
      const numValue = parseFloat(value);
      updateValueDisplay(index, numValue);
      setParameter(index, numValue);
    }

    // Menu change handler
    function onMenuChange(index, value) {
      setParameter(index, parseFloat(value));
    }

    // Radio button handler
    function onRadioChange(index, value) {
      const container = document.getElementById('radio_' + index);
      if (container) {
        container.querySelectorAll('.radio-option').forEach(opt => {
          opt.classList.toggle('selected', parseFloat(opt.dataset.value) === value);
        });
      }
      setParameter(index, value);
    }

    // Button handlers
    function onButtonDown(index) {
      const btn = document.getElementById('param_' + index);
      if (btn) btn.classList.add('active');
      setParameter(index, 1);
    }

    function onButtonUp(index) {
      const btn = document.getElementById('param_' + index);
      if (btn) btn.classList.remove('active');
      setParameter(index, 0);
    }

    // Toggle handler
    function onToggleChange(index, checked) {
      setParameter(index, checked ? 1 : 0);
    }

    // Group collapse toggle
    function toggleGroup(groupEl) {
      groupEl.classList.toggle('collapsed');
    }

    // Called from C++ to update parameter value
    function updateParameter(index, value) {
      // Update slider
      const slider = document.getElementById('param_' + index);
      if (slider && slider.type === 'range') {
        slider.value = value;
        updateValueDisplay(index, value);
        return;
      }

      // Update knob
      const knob = document.getElementById('knob_' + index);
      if (knob) {
        const min = parseFloat(knob.dataset.min);
        const max = parseFloat(knob.dataset.max);
        updateKnob(index, value, min, max);
        return;
      }

      // Update toggle
      if (slider && slider.type === 'checkbox') {
        slider.checked = value > 0.5;
        return;
      }

      // Update select
      if (slider && slider.tagName === 'SELECT') {
        slider.value = value;
        return;
      }

      // Update radio
      const radio = document.getElementById('radio_' + index);
      if (radio) {
        radio.querySelectorAll('.radio-option').forEach(opt => {
          opt.classList.toggle('selected', Math.abs(parseFloat(opt.dataset.value) - value) < 0.001);
        });
        return;
      }
    }

    // Fallback for testing in browser
    if (typeof setParameter === 'undefined') {
      window.setParameter = function(index, value) {
        console.log('setParameter(' + index + ', ' + value + ')');
      };
    }

    // Initialize all knobs on page load
    document.querySelectorAll('.knob-container').forEach(knob => {
      const index = parseInt(knob.dataset.index);
      const min = parseFloat(knob.dataset.min);
      const max = parseFloat(knob.dataset.max);
      const value = parseFloat(knob.dataset.value);
      updateKnob(index, value, min, max);
    });
)";

  // Add keyboard JavaScript for polyphonic instruments
  if (isPolyphonic && options.showKeyboard)
  {
    js << R"(
    // Virtual Keyboard
    const keyboardEl = document.getElementById('keyboard');
    let baseOctave = )" << options.baseOctave << R"(;
    const numOctaves = )" << options.keyboardOctaves << R"(;
    const activeNotes = new Map();
    const keyboardNotes = new Map();

    const whiteNotes = [0, 2, 4, 5, 7, 9, 11];
    const blackNotes = [1, 3, 6, 8, 10];
    const blackKeyPositions = [0.7, 1.7, 3.7, 4.7, 5.7];

    const keyMap = {
      'a': 0, 'w': 1, 's': 2, 'e': 3, 'd': 4, 'f': 5, 't': 6,
      'g': 7, 'y': 8, 'h': 9, 'u': 10, 'j': 11, 'k': 12, 'o': 13,
      'l': 14, 'p': 15, ';': 16, "'": 17
    };

    function getVelocity() {
      const slider = document.getElementById('velocity-slider');
      return slider ? parseFloat(slider.value) : 0.8;
    }

    function noteOn(note, velocity) {
      if (typeof sendMidiNoteOn === 'function') {
        sendMidiNoteOn(0, note, velocity);
      }
    }

    function noteOff(note) {
      if (typeof sendMidiNoteOff === 'function') {
        sendMidiNoteOff(0, note);
      }
    }

    function updateOctaveDisplay() {
      const display = document.getElementById('octave-display');
      if (display) {
        display.textContent = `C${baseOctave} - C${baseOctave + numOctaves}`;
      }
    }

    function changeOctave(delta) {
      const newOctave = baseOctave + delta;
      if (newOctave >= 0 && newOctave <= 8) {
        baseOctave = newOctave;
        updateOctaveDisplay();
        buildKeyboard();
      }
    }

    function buildKeyboard() {
      if (!keyboardEl) return;
      keyboardEl.innerHTML = '';

      const totalWhiteKeys = numOctaves * 7 + 1;

      for (let i = 0; i < totalWhiteKeys; i++) {
        const octave = Math.floor(i / 7);
        const noteInOctave = whiteNotes[i % 7] || 0;
        const midiNote = (baseOctave + octave) * 12 + noteInOctave;

        const key = document.createElement('div');
        key.className = 'white-key';
        key.dataset.note = midiNote;

        if (i % 7 === 0) {
          const label = document.createElement('span');
          label.className = 'key-label';
          label.textContent = `C${baseOctave + octave}`;
          key.appendChild(label);
        }

        keyboardEl.appendChild(key);
      }

      const whiteKeyWidth = 100 / totalWhiteKeys;
      const blackKeyWidth = 5.5;

      for (let octave = 0; octave < numOctaves; octave++) {
        for (let i = 0; i < blackNotes.length; i++) {
          const noteInOctave = blackNotes[i];
          const midiNote = (baseOctave + octave) * 12 + noteInOctave;
          const whiteKeyIndex = blackKeyPositions[i] + octave * 7;
          const leftPos = (whiteKeyIndex + 1) * whiteKeyWidth - blackKeyWidth / 2;

          const key = document.createElement('div');
          key.className = 'black-key';
          key.dataset.note = midiNote;
          key.style.left = `${leftPos}%`;

          keyboardEl.appendChild(key);
        }
      }

      const allKeys = keyboardEl.querySelectorAll('.white-key, .black-key');
      allKeys.forEach(key => {
        key.addEventListener('mousedown', handleKeyDown);
        key.addEventListener('mouseup', handleKeyUp);
        key.addEventListener('mouseleave', handleKeyUp);
        key.addEventListener('touchstart', handleTouchStart);
        key.addEventListener('touchend', handleTouchEnd);
      });
    }

    function handleKeyDown(e) {
      e.preventDefault();
      const note = parseInt(e.target.dataset.note);
      if (!activeNotes.has(note)) {
        activeNotes.set(note, true);
        e.target.classList.add('active');
        noteOn(note, getVelocity());
      }
    }

    function handleKeyUp(e) {
      const note = parseInt(e.target.dataset.note);
      if (activeNotes.has(note)) {
        activeNotes.delete(note);
        e.target.classList.remove('active');
        noteOff(note);
      }
    }

    function handleTouchStart(e) {
      e.preventDefault();
      handleKeyDown(e);
    }

    function handleTouchEnd(e) {
      e.preventDefault();
      handleKeyUp(e);
    }

    document.addEventListener('keydown', (e) => {
      if (e.repeat) return;
      const key = e.key.toLowerCase();
      if (keyMap.hasOwnProperty(key)) {
        const noteOffset = keyMap[key];
        const midiNote = baseOctave * 12 + noteOffset;
        if (!keyboardNotes.has(key)) {
          keyboardNotes.set(key, midiNote);
          noteOn(midiNote, getVelocity());
          const keyEl = keyboardEl.querySelector(`[data-note="${midiNote}"]`);
          if (keyEl) keyEl.classList.add('active');
        }
      }
    });

    document.addEventListener('keyup', (e) => {
      const key = e.key.toLowerCase();
      if (keyboardNotes.has(key)) {
        const midiNote = keyboardNotes.get(key);
        keyboardNotes.delete(key);
        noteOff(midiNote);
        const keyEl = keyboardEl.querySelector(`[data-note="${midiNote}"]`);
        if (keyEl) keyEl.classList.remove('active');
      }
    });

    if (typeof sendMidiNoteOn === 'undefined') {
      window.sendMidiNoteOn = (ch, note, vel) => console.log('noteOn', note, vel);
    }
    if (typeof sendMidiNoteOff === 'undefined') {
      window.sendMidiNoteOff = (ch, note) => console.log('noteOff', note);
    }

    buildKeyboard();
)";
  }

  return js.str();
}

// Generate keyboard HTML
std::string generateKeyboardHTML(const WebViewUIOptions& options)
{
  std::ostringstream html;

  html << "<div class=\"keyboard-container\">\n"
       << "  <div class=\"keyboard-header\">\n"
       << "    <span class=\"keyboard-title\">Virtual Keyboard</span>\n"
       << "    <div class=\"keyboard-controls\">\n"
       << "      <button class=\"octave-btn\" onclick=\"changeOctave(-1)\">-</button>\n"
       << "      <span class=\"octave-display\" id=\"octave-display\">C" << options.baseOctave
       << " - C" << (options.baseOctave + options.keyboardOctaves) << "</span>\n"
       << "      <button class=\"octave-btn\" onclick=\"changeOctave(1)\">+</button>\n"
       << "      <div class=\"velocity-container\">\n"
       << "        <span class=\"velocity-label\">Vel:</span>\n"
       << "        <input type=\"range\" class=\"velocity-slider\" id=\"velocity-slider\" min=\"0\" max=\"1\" step=\"0.01\" value=\"0.8\">\n"
       << "      </div>\n"
       << "    </div>\n"
       << "  </div>\n"
       << "  <div class=\"keyboard\" id=\"keyboard\"></div>\n"
       << "</div>\n";

  return html.str();
}

} // anonymous namespace

std::string generateFaustWebViewHTML(const FaustUIMetadata& metadata, const std::string& errorMessage)
{
  WebViewUIOptions defaultOptions;
  return generateFaustWebViewHTML(metadata, defaultOptions, errorMessage);
}

std::string generateFaustWebViewHTML(const FaustUIMetadata& metadata, const WebViewUIOptions& options,
                                     const std::string& errorMessage)
{
  std::ostringstream html;

  // HTML header
  html << "<!DOCTYPE html>\n"
       << "<html>\n"
       << "<head>\n"
       << "  <meta charset=\"UTF-8\">\n"
       << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
       << "  <title>" << escapeHTML(metadata.pluginName) << "</title>\n"
       << "  <style>" << generateCSS(options) << "</style>\n"
       << "</head>\n"
       << "<body>\n"
       << "  <h1>" << escapeHTML(metadata.pluginName) << "</h1>\n";

  // Error message if present
  if (!errorMessage.empty())
  {
    html << "  <div class=\"error-container\">\n"
         << "    <div class=\"error-title\">DSP Compilation Error</div>\n"
         << "    <div class=\"error-message\">" << escapeHTML(errorMessage) << "</div>\n"
         << "  </div>\n";
  }

  // Virtual keyboard for polyphonic instruments
  if (metadata.isPolyphonic && options.showKeyboard)
  {
    html << generateKeyboardHTML(options);
  }

  // Root group content
  if (metadata.root.children.empty())
  {
    html << "  <div class=\"no-params\">\n"
         << "    <p>No parameters available.</p>\n"
         << "  </div>\n";
  }
  else
  {
    // If root has only one child group, render that group directly (avoid extra nesting)
    bool hasSingleChildGroup = (metadata.root.children.size() == 1 &&
                                 std::holds_alternative<GroupBox>(metadata.root.children[0]));

    if (hasSingleChildGroup)
    {
      const auto& box = std::get<GroupBox>(metadata.root.children[0]);
      if (box.group)
      {
        html << "  <div class=\"group\">\n";
        if (!box.group->label.empty() && options.showGroupHeaders)
        {
          html << "    <div class=\"group-header\" onclick=\"toggleGroup(this.parentElement)\">"
               << escapeHTML(box.group->label) << "</div>\n";
        }
        generateGroupContent(html, *box.group, options);
        html << "  </div>\n";
      }
    }
    else
    {
      // Multiple groups or direct parameters - render with root wrapper
      html << "  <div class=\"group\">\n";
      if (!metadata.root.label.empty() && options.showGroupHeaders)
      {
        html << "    <div class=\"group-header\" onclick=\"toggleGroup(this.parentElement)\">"
             << escapeHTML(metadata.root.label) << "</div>\n";
      }
      generateGroupContent(html, metadata.root, options);
      html << "  </div>\n";
    }
  }

  // JavaScript
  html << "  <script>" << generateJavaScript(options, metadata.isPolyphonic) << "  </script>\n";

  // Close HTML
  html << "</body>\n"
       << "</html>\n";

  return html.str();
}

} // namespace faust
} // namespace mplug
