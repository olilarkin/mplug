#pragma once

// HTML for the WCLAP host editor, shared by the platform-specific editor implementations

#include <string>

namespace wclap_host
{

inline std::string generateEditorHTML(const std::string& currentPath, const std::string& pluginName, double mixValue)
{
  std::string escapedPath = currentPath;
  std::string escapedName = pluginName.empty() ? "None" : pluginName;

  // Simple HTML escaping
  for (auto& c : escapedPath)
  {
    if (c == '"') c = '\'';
  }

  return R"HTML(<!DOCTYPE html>
<html>
<head>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
      background: #1e1e2e;
      color: #cdd6f4;
      padding: 24px;
      height: 100vh;
      overflow: hidden;
    }
    h1 {
      font-size: 18px;
      font-weight: 600;
      margin-bottom: 24px;
      color: #cdd6f4;
    }
    .section {
      margin-bottom: 20px;
    }
    .label {
      font-size: 11px;
      font-weight: 500;
      color: #6c7086;
      text-transform: uppercase;
      letter-spacing: 0.5px;
      margin-bottom: 8px;
    }
    .file-input-wrapper {
      position: relative;
      display: inline-block;
    }
    .file-button {
      background: #313244;
      color: #cdd6f4;
      border: 1px solid #45475a;
      padding: 10px 20px;
      border-radius: 6px;
      cursor: pointer;
      font-size: 13px;
      transition: all 0.15s ease;
    }
    .file-button:hover {
      background: #45475a;
      border-color: #585b70;
    }
    input[type="file"] {
      position: absolute;
      left: 0;
      top: 0;
      opacity: 0;
      width: 100%;
      height: 100%;
      cursor: pointer;
    }
    .plugin-info {
      background: #313244;
      border-radius: 8px;
      padding: 16px;
      margin-top: 8px;
    }
    .plugin-name {
      font-size: 15px;
      font-weight: 500;
      color: #a6e3a1;
      margin-bottom: 4px;
    }
    .plugin-path {
      font-size: 11px;
      color: #6c7086;
      word-break: break-all;
      line-height: 1.4;
    }
    .slider-container {
      display: flex;
      align-items: center;
      gap: 12px;
    }
    input[type="range"] {
      flex: 1;
      height: 6px;
      -webkit-appearance: none;
      background: #313244;
      border-radius: 3px;
      outline: none;
    }
    input[type="range"]::-webkit-slider-thumb {
      -webkit-appearance: none;
      width: 16px;
      height: 16px;
      background: #89b4fa;
      border-radius: 50%;
      cursor: pointer;
      transition: background 0.15s ease;
    }
    input[type="range"]::-webkit-slider-thumb:hover {
      background: #b4befe;
    }
    .mix-value {
      font-size: 13px;
      font-weight: 500;
      color: #89b4fa;
      min-width: 45px;
      text-align: right;
    }
    .status {
      font-size: 12px;
      color: #f38ba8;
      margin-top: 8px;
      display: none;
    }
    .status.visible {
      display: block;
    }
    .status.success {
      color: #a6e3a1;
    }
  </style>
</head>
<body>
  <h1>WCLAP Host</h1>

  <div class="section">
    <div class="label">Load Plugin</div>
    <button class="file-button" onclick="openFilePicker()">Choose WCLAP...</button>
    <div id="status" class="status"></div>
  </div>

  <div class="section">
    <div class="label">Loaded Plugin</div>
    <div class="plugin-info">
      <div class="plugin-name" id="pluginName">)HTML" + escapedName + R"HTML(</div>
      <div class="plugin-path" id="pluginPath">)HTML" + escapedPath + R"HTML(</div>
    </div>
  </div>

  <div class="section">
    <div class="label">Mix (Dry/Wet)</div>
    <div class="slider-container">
      <input type="range" id="mix" min="0" max="100" value=")HTML" + std::to_string(static_cast<int>(mixValue)) + R"HTML(" oninput="handleMixChange(this.value)">
      <span class="mix-value" id="mixValue">)HTML" + std::to_string(static_cast<int>(mixValue)) + R"HTML(%</span>
    </div>
  </div>

  <script>
    function showStatus(message, isError) {
      const status = document.getElementById('status');
      status.textContent = message;
      status.className = 'status visible' + (isError ? '' : ' success');
      setTimeout(() => { status.className = 'status'; }, 3000);
    }

    async function openFilePicker() {
      try {
        const result = await openAndLoadWclap();
        if (result && result.success) {
          document.getElementById('pluginName').textContent = result.name || 'Loaded';
          document.getElementById('pluginPath').textContent = result.path || '';
          showStatus('Plugin loaded successfully!', false);
        } else {
          // User cancelled or load failed - only show error if not cancelled
          if (result && result.success === false) {
            // Don't show error for cancel
          }
        }
      } catch (e) {
        showStatus('Error: ' + e.message, true);
      }
    }

    function handleMixChange(value) {
      setMix(parseFloat(value));
      document.getElementById('mixValue').textContent = value + '%';
    }
  </script>
</body>
</html>)HTML";
}

} // namespace wclap_host
