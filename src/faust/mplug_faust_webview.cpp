// MPlug Faust WebView UI Generation

#include <mplug/mplug_faust.h>

#include <choc/text/choc_StringUtilities.h>

#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace mplug::faust
{

std::string generateFaustWebViewHTML(const ParameterMapping* mappings, std::size_t count, std::string_view pluginName,
                                      std::string_view errorMessage)
{
  std::ostringstream html;

  // Group parameters by their group path
  std::map<std::string, std::vector<std::size_t>> groupedParams;
  for (std::size_t i = 0; i < count; ++i)
  {
    std::string group = mappings[i].group;
    if (group.empty())
    {
      group = "Main";
    }
    groupedParams[group].push_back(i);
  }

  // HTML header
  html << R"(<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>)" << pluginName << R"(</title>
  <style>
    :root {
      --bg-color: #1a1a1a;
      --surface-color: #2a2a2a;
      --border-color: #3a3a3a;
      --text-color: #e0e0e0;
      --text-secondary: #a0a0a0;
      --accent-color: #4a9eff;
      --accent-hover: #6ab0ff;
    }

    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
    }

    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
      background-color: var(--bg-color);
      color: var(--text-color);
      padding: 16px;
      min-height: 100vh;
    }

    h1 {
      font-size: 24px;
      font-weight: 600;
      margin-bottom: 20px;
      color: var(--text-color);
    }

    .group {
      background-color: var(--surface-color);
      border: 1px solid var(--border-color);
      border-radius: 8px;
      margin-bottom: 16px;
      overflow: hidden;
    }

    .group-header {
      background-color: var(--border-color);
      padding: 10px 16px;
      font-weight: 500;
      font-size: 14px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }

    .group-content {
      padding: 16px;
      display: grid;
      grid-template-columns: repeat(auto-fill, minmax(200px, 1fr));
      gap: 16px;
    }

    .parameter {
      display: flex;
      flex-direction: column;
      gap: 8px;
    }

    .param-header {
      display: flex;
      justify-content: space-between;
      align-items: baseline;
    }

    .param-name {
      font-size: 13px;
      font-weight: 500;
    }

    .param-value {
      font-size: 12px;
      color: var(--text-secondary);
      font-family: monospace;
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
      width: 16px;
      height: 16px;
      background: var(--accent-color);
      border-radius: 50%;
      cursor: pointer;
      transition: background 0.15s;
    }

    input[type="range"]::-webkit-slider-thumb:hover {
      background: var(--accent-hover);
    }

    input[type="range"]::-moz-range-thumb {
      width: 16px;
      height: 16px;
      background: var(--accent-color);
      border-radius: 50%;
      cursor: pointer;
      border: none;
    }

    .button-param {
      padding: 8px 16px;
      background-color: var(--border-color);
      border: none;
      border-radius: 4px;
      color: var(--text-color);
      font-size: 13px;
      cursor: pointer;
      transition: background-color 0.15s;
    }

    .button-param:hover {
      background-color: var(--accent-color);
    }

    .button-param.active {
      background-color: var(--accent-color);
    }

    .error-container {
      background-color: #3a2020;
      border: 1px solid #8b4040;
      border-radius: 8px;
      padding: 16px;
      margin-bottom: 16px;
    }

    .error-title {
      color: #ff6b6b;
      font-weight: 600;
      margin-bottom: 8px;
      font-size: 14px;
    }

    .error-message {
      font-family: monospace;
      font-size: 12px;
      color: #e0a0a0;
      white-space: pre-wrap;
      word-break: break-word;
    }

    .no-params {
      color: var(--text-secondary);
      text-align: center;
      padding: 40px;
    }
  </style>
</head>
<body>
  <h1>)" << pluginName << R"(</h1>
)";

  // Show error message if DSP failed to compile
  if (!errorMessage.empty())
  {
    html << R"(  <div class="error-container">
    <div class="error-title">DSP Compilation Error</div>
    <div class="error-message">)" << errorMessage << R"(</div>
  </div>
)";
  }
  else if (count == 0)
  {
    html << R"(  <div class="no-params">
    <p>No parameters available.</p>
    <p style="font-size: 12px; margin-top: 8px;">The DSP file may not have loaded correctly.</p>
  </div>
)";
  }

  // Generate parameter controls grouped by section
  for (const auto& [group, indices] : groupedParams)
  {
    html << R"(  <div class="group">
    <div class="group-header">)" << group << R"(</div>
    <div class="group-content">
)";

    for (std::size_t index : indices)
    {
      const auto& param = mappings[index];

      // Skip hidden parameters
      if (hasFlag(param.flags, ParameterFlags::Hidden))
      {
        continue;
      }

      // Escape parameter name for use in HTML/JS
      std::string safeName = param.name;
      for (char& c : safeName)
      {
        if (c == '"' || c == '\'' || c == '<' || c == '>')
        {
          c = '_';
        }
      }

      if (param.isButton)
      {
        // Button parameter
        html << "      <div class=\"parameter\">\n"
             << "        <button class=\"button-param\" id=\"param_" << index << "\"\n"
             << "                onmousedown=\"setParameter(" << index << ", 1)\"\n"
             << "                onmouseup=\"setParameter(" << index << ", 0)\"\n"
             << "                onmouseleave=\"setParameter(" << index << ", 0)\">" << safeName << "</button>\n"
             << "      </div>\n";
      }
      else
      {
        // Slider parameter
        html << "      <div class=\"parameter\">\n"
             << "        <div class=\"param-header\">\n"
             << "          <span class=\"param-name\">" << safeName << "</span>\n"
             << "          <span class=\"param-value\" id=\"value_" << index << "\">" << param.init << "</span>\n"
             << "        </div>\n"
             << "        <input type=\"range\" id=\"param_" << index << "\"\n"
             << "               min=\"" << param.min << "\"\n"
             << "               max=\"" << param.max << "\"\n"
             << "               step=\"" << param.step << "\"\n"
             << "               value=\"" << param.init << "\"\n"
             << "               oninput=\"onParamChange(" << index << ", this.value)\">\n"
             << "      </div>\n";
      }
    }

    html << R"(    </div>
  </div>
)";
  }

  // JavaScript for parameter binding
  html << R"(  <script>
    // Called when user changes a parameter via slider
    function onParamChange(index, value) {
      const numValue = parseFloat(value);
      document.getElementById('value_' + index).textContent = numValue.toFixed(2);
      setParameter(index, numValue);
    }

    // Called from C++ to set parameter value (bidirectional binding)
    function updateParameter(index, value) {
      const slider = document.getElementById('param_' + index);
      const valueLabel = document.getElementById('value_' + index);
      if (slider) {
        slider.value = value;
      }
      if (valueLabel) {
        valueLabel.textContent = parseFloat(value).toFixed(2);
      }
    }

    // setParameter is provided by the mPlug WebView bridge
    // It sends the parameter change to the C++ plugin
    if (typeof setParameter === 'undefined') {
      // Fallback for testing in browser
      window.setParameter = function(index, value) {
        console.log('setParameter(' + index + ', ' + value + ')');
      };
    }
  </script>
</body>
</html>
)";

  return html.str();
}

} // namespace mplug::faust
