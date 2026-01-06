#pragma once

#include "mplug_app_midi.h"

#include <choc/audio/io/choc_AudioMIDIPlayer.h>

#include <sstream>
#include <string>
#include <vector>

namespace mplug::app
{

// Strip manufacturer prefix (e.g., "Apple Inc.: MacBook Pro Speakers" -> "MacBook Pro Speakers")
inline std::string stripManufacturerPrefix(const std::string& name)
{
  auto colonPos = name.find(": ");
  if (colonPos != std::string::npos)
    return name.substr(colonPos + 2);
  return name;
}

// Current audio settings for display in preferences
struct AudioSettings
{
  std::string inputDeviceID;
  std::string outputDeviceID;
  uint32_t sampleRate = 0;
  uint32_t blockSize = 256;
  std::string midiInputDevice;   // Empty = all devices
  std::string midiOutputDevice;  // Empty = all devices
};

// Generate the HTML for the audio preferences dialog
inline std::string generatePreferencesUI(
    choc::audio::io::AudioMIDIPlayer& player,
    MidiManager& midiManager,
    const AudioSettings& currentSettings,
    bool audioInputEnabled = true,
    bool midiInputEnabled = true,
    bool midiOutputEnabled = true)
{
  std::ostringstream html;

  html << R"(<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<style>
* { box-sizing: border-box; margin: 0; padding: 0; }
html, body { overflow: hidden; height: 100%; }
body {
  font-family: -apple-system, BlinkMacSystemFont, sans-serif;
  font-size: 12px;
  background: #2a2a2a;
  color: #ddd;
  padding: 12px;
  display: flex;
  flex-direction: column;
  height: 100%;
  user-select: none;
  -webkit-user-select: none;
}
.section { margin-bottom: 14px; }
.section-title {
  font-size: 10px;
  font-weight: 500;
  text-transform: uppercase;
  letter-spacing: 0.5px;
  color: #777;
  margin-bottom: 8px;
}
.form-row {
  display: flex;
  align-items: center;
  margin-bottom: 8px;
}
.form-row label {
  width: 90px;
  flex-shrink: 0;
  color: #aaa;
}
.form-row select {
  flex: 1;
  padding: 5px 8px;
  background: #333;
  border: 1px solid #444;
  border-radius: 3px;
  color: #ddd;
  font-size: 12px;
  -webkit-appearance: none;
  appearance: none;
  background-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='8' height='8'%3E%3Cpath fill='%23888' d='M0 2l4 4 4-4z'/%3E%3C/svg%3E");
  background-repeat: no-repeat;
  background-position: right 8px center;
  padding-right: 24px;
}
.form-row select:focus {
  outline: none;
  border-color: #0a84ff;
}
.spacer { flex: 1; }
.button-row {
  display: flex;
  justify-content: flex-end;
  gap: 8px;
  padding-top: 10px;
  border-top: 1px solid #3a3a3a;
}
button {
  padding: 5px 14px;
  border-radius: 3px;
  font-size: 12px;
  cursor: pointer;
  border: 1px solid #444;
  background: #383838;
  color: #ddd;
}
button:hover { background: #404040; }
button.primary {
  background: #0a84ff;
  border-color: #0a84ff;
  color: #fff;
}
button.primary:hover { background: #0070e0; }
.section.disabled, .form-row.disabled { opacity: 0.4; pointer-events: none; }
</style>
</head>
<body>

<div class="section">
  <div class="section-title">Audio Devices</div>
  <div class="form-row">
    <label>Output</label>
    <select id="outputDevice">
)";

  // Output devices
  auto outputDevices = player.getAvailableOutputDevices();
  bool outputIsDefault = currentSettings.outputDeviceID.empty();
  html << "      <option value=\"\"" << (outputIsDefault ? " selected" : "") << ">System Default</option>\n";
  for (const auto& device : outputDevices)
  {
    bool selected = !outputIsDefault && (device.deviceID == currentSettings.outputDeviceID);
    html << "      <option value=\"" << device.deviceID << "\"" << (selected ? " selected" : "") << ">"
         << stripManufacturerPrefix(device.name) << "</option>\n";
  }

  html << R"(    </select>
  </div>
  <div class="form-row)";

  if (!audioInputEnabled)
    html << " disabled";

  html << R"(">
    <label>Input</label>
    <select id="inputDevice">
)";

  // Input devices
  auto inputDevices = player.getAvailableInputDevices();
  bool inputIsDefault = currentSettings.inputDeviceID.empty();
  html << "      <option value=\"\"" << (inputIsDefault ? " selected" : "") << ">System Default</option>\n";
  for (const auto& device : inputDevices)
  {
    bool selected = !inputIsDefault && (device.deviceID == currentSettings.inputDeviceID);
    html << "      <option value=\"" << device.deviceID << "\"" << (selected ? " selected" : "") << ">"
         << stripManufacturerPrefix(device.name) << "</option>\n";
  }

  html << R"(    </select>
  </div>
</div>

<div class="section">
  <div class="section-title">Settings</div>
  <div class="form-row">
    <label>Sample Rate</label>
    <select id="sampleRate">
)";

  // Sample rates
  auto sampleRates = player.getAvailableSampleRates();
  if (sampleRates.empty())
  {
    // Provide common defaults if none available
    sampleRates = {44100, 48000, 88200, 96000};
  }
  for (auto rate : sampleRates)
  {
    bool selected = (rate == currentSettings.sampleRate);
    html << "      <option value=\"" << rate << "\"" << (selected ? " selected" : "") << ">"
         << rate << " Hz</option>\n";
  }

  html << R"(    </select>
  </div>
  <div class="form-row">
    <label>Buffer Size</label>
    <select id="blockSize">
)";

  // Block sizes
  auto blockSizes = player.getAvailableBlockSizes();
  if (blockSizes.empty())
  {
    // Provide common defaults if none available
    blockSizes = {64, 128, 256, 512, 1024, 2048};
  }
  for (auto size : blockSizes)
  {
    bool selected = (size == currentSettings.blockSize);
    html << "      <option value=\"" << size << "\"" << (selected ? " selected" : "") << ">"
         << size << " samples</option>\n";
  }

  html << R"HTML(    </select>
  </div>
</div>

<div class="section)HTML";

  if (!midiInputEnabled && !midiOutputEnabled)
    html << " disabled";

  html << R"HTML(">
  <div class="section-title">MIDI Devices</div>
  <div class="form-row)HTML";

  if (!midiInputEnabled)
    html << " disabled";

  html << R"HTML(">
    <label>Input</label>
    <select id="midiInput">
)HTML";

  // MIDI input devices (using libremidi via MidiManager)
  auto midiInputDevices = midiManager.getInputDevices();
  bool midiInputIsAll = currentSettings.midiInputDevice.empty();
  html << "      <option value=\"\"" << (midiInputIsAll ? " selected" : "") << ">All Devices</option>\n";
  for (const auto& device : midiInputDevices)
  {
    bool selected = !midiInputIsAll && (device.name == currentSettings.midiInputDevice);
    html << "      <option value=\"" << device.name << "\"" << (selected ? " selected" : "") << ">"
         << device.displayName << "</option>\n";
  }

  html << R"HTML(    </select>
  </div>
  <div class="form-row)HTML";

  if (!midiOutputEnabled)
    html << " disabled";

  html << R"HTML(">
    <label>Output</label>
    <select id="midiOutput">
)HTML";

  // MIDI output devices (using libremidi via MidiManager)
  auto midiOutputDevices = midiManager.getOutputDevices();
  bool midiOutputIsAll = currentSettings.midiOutputDevice.empty();
  html << "      <option value=\"\"" << (midiOutputIsAll ? " selected" : "") << ">All Devices</option>\n";
  for (const auto& device : midiOutputDevices)
  {
    bool selected = !midiOutputIsAll && (device.name == currentSettings.midiOutputDevice);
    html << "      <option value=\"" << device.name << "\"" << (selected ? " selected" : "") << ">"
         << device.displayName << "</option>\n";
  }

  html << R"HTML(    </select>
  </div>
</div>

<div class="spacer"></div>

<div class="button-row">
  <button onclick="openAudioMidiSetup()" style="margin-right: auto;">Audio/MIDI Setup…</button>
  <button onclick="closePreferencesWindow()">Cancel</button>
  <button class="primary" onclick="applySettings()">Apply</button>
</div>

<script>
function applySettings() {
  const settings = {
    outputDeviceID: document.getElementById('outputDevice').value,
    inputDeviceID: document.getElementById('inputDevice').value,
    sampleRate: parseInt(document.getElementById('sampleRate').value),
    blockSize: parseInt(document.getElementById('blockSize').value),
    midiInputDevice: document.getElementById('midiInput').value,
    midiOutputDevice: document.getElementById('midiOutput').value
  };
  applyAudioSettings(JSON.stringify(settings));
}
</script>
</body>
</html>
)HTML";

  return html.str();
}

} // namespace mplug::app
