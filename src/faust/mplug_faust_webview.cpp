// MPlug Faust WebView UI Generation

#include <mplug/mplug_faust.h>
#include <mplug/faust/FaustUIMetadata.h>
#include <mplug/faust/FaustWebViewUI.h>

#include <choc/text/choc_StringUtilities.h>

#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace mplug::faust
{

namespace
{

// Check if parameter is a polyphonic control (should be hidden)
bool isPolyParameter(const char* name)
{
  // Standard Faust polyphonic parameter names and voice controls
  return (strcmp(name, "freq") == 0 || strcmp(name, "frequency") == 0 ||
          strcmp(name, "gate") == 0 ||
          strcmp(name, "gain") == 0 || strcmp(name, "velocity") == 0 ||
          strcmp(name, "Panic") == 0 || strcmp(name, "panic") == 0);
}

// Convert ParameterMapping to enhanced ParameterMetadata
ParameterMetadata convertParameter(const ParameterMapping& mapping, int index, bool isPolyphonic)
{
  ParameterMetadata meta;
  meta.label = mapping.name;
  meta.path = std::string("/") + (mapping.group[0] ? mapping.group : "Main") + "/" + mapping.name;
  meta.index = index;
  meta.min = static_cast<float>(mapping.min);
  meta.max = static_cast<float>(mapping.max);
  meta.defaultValue = static_cast<float>(mapping.init);
  meta.step = static_cast<float>(mapping.step);
  meta.isButton = mapping.isButton;
  meta.isReadOnly = mapping.isReadOnly;

  // Hide if explicitly hidden OR if it's a poly parameter in polyphonic mode
  meta.hidden = hasFlag(mapping.flags, ParameterFlags::Hidden) ||
                (isPolyphonic && isPolyParameter(mapping.name));

  // Convert unit
  switch (mapping.unit)
  {
    case ParameterUnit::Decibels:
      meta.unit = "dB";
      break;
    case ParameterUnit::Percent:
      meta.unit = "%";
      break;
    case ParameterUnit::Hertz:
      meta.unit = "Hz";
      break;
    case ParameterUnit::Milliseconds:
      meta.unit = "ms";
      break;
    case ParameterUnit::Seconds:
      meta.unit = "s";
      break;
    case ParameterUnit::Semitones:
      meta.unit = "st";
      break;
    case ParameterUnit::Cents:
      meta.unit = "cents";
      break;
    case ParameterUnit::Octaves:
      meta.unit = "oct";
      break;
    default:
      meta.unit = "";
  }

  // Determine widget style
  if (mapping.isButton)
  {
    meta.style = WidgetStyle::Button;
  }
  else if (mapping.max - mapping.min < 1.5 && mapping.step >= 0.99)
  {
    // Binary parameter - use toggle
    meta.style = WidgetStyle::Toggle;
  }
  else
  {
    // Default to knob for most parameters (better for audio plugins)
    meta.style = WidgetStyle::Knob;
  }

  return meta;
}

// Count visible parameters in a group
int countVisibleParameters(const GroupMetadata& group)
{
  int count = 0;
  for (const auto& element : group.children)
  {
    if (std::holds_alternative<ParameterMetadata>(element))
    {
      const auto& param = std::get<ParameterMetadata>(element);
      if (!param.hidden)
      {
        ++count;
      }
    }
  }
  return count;
}

// Convert ParameterMapping array to FaustUIMetadata
FaustUIMetadata convertToMetadata(const ParameterMapping* mappings, std::size_t count, std::string_view pluginName,
                                   bool isPolyphonic)
{
  FaustUIMetadata metadata;
  metadata.pluginName = std::string(pluginName);
  metadata.isPolyphonic = isPolyphonic;
  metadata.root.label = "";  // No label for root group

  // Group parameters by their group path
  std::map<std::string, GroupMetadata> groups;

  for (std::size_t i = 0; i < count; ++i)
  {
    std::string groupName = mappings[i].group;
    if (groupName.empty())
    {
      groupName = "Main";
    }

    auto param = convertParameter(mappings[i], static_cast<int>(i), isPolyphonic);
    groups[groupName].addParameter(std::move(param));
  }

  // Add groups to root, skipping empty groups and merging small ones
  for (auto& [name, group] : groups)
  {
    int visibleCount = countVisibleParameters(group);

    // Skip groups with no visible parameters
    if (visibleCount == 0)
    {
      continue;
    }

    group.label = name;
    group.type = GroupType::Vertical;
    metadata.root.addGroup(std::move(group));
  }

  return metadata;
}

} // anonymous namespace

std::string generateFaustWebViewHTML(const ParameterMapping* mappings, std::size_t count, std::string_view pluginName,
                                      std::string_view errorMessage, bool isPolyphonic)
{
  // Convert to new metadata format and use new generator
  auto metadata = convertToMetadata(mappings, count, pluginName, isPolyphonic);

  WebViewUIOptions options;
  options.knobSize = 64;
  options.minParameterWidth = 56;
  options.showKeyboard = isPolyphonic;

  return generateFaustWebViewHTML(metadata, options, std::string(errorMessage));
}

// Legacy implementation kept for reference and fallback
std::string generateFaustWebViewHTMLLegacy(const ParameterMapping* mappings, std::size_t count, std::string_view pluginName,
                                            std::string_view errorMessage, bool isPolyphonic)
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

    /* Virtual Keyboard Styles */
    .keyboard-container {
      background-color: var(--surface-color);
      border: 1px solid var(--border-color);
      border-radius: 8px;
      margin-bottom: 16px;
      padding: 16px;
    }

    .keyboard-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 12px;
    }

    .keyboard-title {
      font-weight: 500;
      font-size: 14px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }

    .keyboard-controls {
      display: flex;
      gap: 8px;
      align-items: center;
    }

    .octave-btn {
      padding: 4px 12px;
      background-color: var(--border-color);
      border: none;
      border-radius: 4px;
      color: var(--text-color);
      font-size: 12px;
      cursor: pointer;
    }

    .octave-btn:hover {
      background-color: var(--accent-color);
    }

    .octave-display {
      font-size: 12px;
      color: var(--text-secondary);
      min-width: 60px;
      text-align: center;
    }

    .velocity-container {
      display: flex;
      align-items: center;
      gap: 8px;
    }

    .velocity-label {
      font-size: 12px;
      color: var(--text-secondary);
    }

    .velocity-slider {
      width: 80px;
    }

    .keyboard {
      display: flex;
      position: relative;
      height: 100px;
      user-select: none;
      touch-action: none;
    }

    .white-key {
      flex: 1;
      height: 100%;
      background: linear-gradient(to bottom, #fafafa 0%, #e8e8e8 100%);
      border: 1px solid #bbb;
      border-top: none;
      border-radius: 0 0 5px 5px;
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
      height: 60%;
      background: linear-gradient(to bottom, #404040 0%, #1a1a1a 100%);
      border-radius: 0 0 4px 4px;
      position: absolute;
      top: 0;
      z-index: 2;
      cursor: pointer;
      box-shadow: 0 2px 4px rgba(0,0,0,0.3);
    }

    .black-key:hover {
      background: linear-gradient(to bottom, #505050 0%, #2a2a2a 100%);
    }

    .black-key.active {
      background: linear-gradient(to bottom, #333 0%, #111 100%);
      height: 58%;
    }

    .key-label {
      position: absolute;
      bottom: 6px;
      left: 50%;
      transform: translateX(-50%);
      font-size: 9px;
      color: #999;
      pointer-events: none;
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

  // Generate virtual keyboard at the bottom for polyphonic instruments
  if (isPolyphonic)
  {
    html << R"HTML(  <div class="keyboard-container">
    <div class="keyboard-header">
      <span class="keyboard-title">Virtual Keyboard</span>
      <div class="keyboard-controls">
        <button class="octave-btn" onclick="changeOctave(-1)">-</button>
        <span class="octave-display" id="octave-display">C4 - C6</span>
        <button class="octave-btn" onclick="changeOctave(1)">+</button>
        <div class="velocity-container">
          <span class="velocity-label">Vel:</span>
          <input type="range" class="velocity-slider" id="velocity-slider" min="0" max="1" step="0.01" value="0.8">
        </div>
      </div>
    </div>
    <div class="keyboard" id="keyboard">
      <!-- Keys are generated by JavaScript -->
    </div>
  </div>
)HTML";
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
)";

  // Add keyboard JavaScript for polyphonic instruments
  if (isPolyphonic)
  {
    html << R"(
    // Virtual Keyboard Implementation
    const keyboardEl = document.getElementById('keyboard');
    let baseOctave = 4;
    const activeNotes = new Map(); // Track active notes for mouse/touch
    const keyboardNotes = new Map(); // Track notes from computer keyboard

    // Note names and their positions
    const noteNames = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
    const whiteNotes = [0, 2, 4, 5, 7, 9, 11]; // C, D, E, F, G, A, B
    const blackNotes = [1, 3, 6, 8, 10]; // C#, D#, F#, G#, A#
    const blackKeyPositions = [0.7, 1.7, 3.7, 4.7, 5.7]; // Relative positions for black keys

    // Computer keyboard mapping (two octaves)
    const keyMap = {
      'a': 0, 'w': 1, 's': 2, 'e': 3, 'd': 4, 'f': 5, 't': 6, 'g': 7, 'y': 8, 'h': 9, 'u': 10, 'j': 11,
      'k': 12, 'o': 13, 'l': 14, 'p': 15, ';': 16, "'": 17
    };

    function getVelocity() {
      const slider = document.getElementById('velocity-slider');
      return slider ? parseFloat(slider.value) : 0.8;
    }

    function noteOn(note, velocity) {
      if (typeof sendMidiNoteOn === 'function') {
        sendMidiNoteOn(0, note, velocity);
      } else {
        console.log('noteOn:', note, velocity);
      }
    }

    function noteOff(note) {
      if (typeof sendMidiNoteOff === 'function') {
        sendMidiNoteOff(0, note);
      } else {
        console.log('noteOff:', note);
      }
    }

    function updateOctaveDisplay() {
      const display = document.getElementById('octave-display');
      if (display) {
        display.textContent = `C${baseOctave} - C${baseOctave + 2}`;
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

      // Build 2 octaves of keys
      const numOctaves = 2;
      const totalWhiteKeys = numOctaves * 7 + 1; // +1 for the final C

      // Create white keys
      for (let i = 0; i < totalWhiteKeys; i++) {
        const octave = Math.floor(i / 7);
        const noteInOctave = whiteNotes[i % 7] || 0;
        const midiNote = (baseOctave + octave) * 12 + noteInOctave;

        const key = document.createElement('div');
        key.className = 'white-key';
        key.dataset.note = midiNote;

        // Add label for C notes
        if (i % 7 === 0) {
          const label = document.createElement('span');
          label.className = 'key-label';
          label.textContent = `C${baseOctave + octave}`;
          key.appendChild(label);
        }

        keyboardEl.appendChild(key);
      }

      // Create black keys - position them between white keys
      const whiteKeyWidth = 100 / totalWhiteKeys;
      const blackKeyWidth = 5.5; // matches CSS width

      for (let octave = 0; octave < numOctaves; octave++) {
        for (let i = 0; i < blackNotes.length; i++) {
          const noteInOctave = blackNotes[i];
          const midiNote = (baseOctave + octave) * 12 + noteInOctave;
          // Position relative to white key index
          const whiteKeyIndex = blackKeyPositions[i] + octave * 7;
          // Center black key on the boundary between white keys
          const leftPos = (whiteKeyIndex + 1) * whiteKeyWidth - blackKeyWidth / 2;

          const key = document.createElement('div');
          key.className = 'black-key';
          key.dataset.note = midiNote;
          key.style.left = `${leftPos}%`;

          keyboardEl.appendChild(key);
        }
      }

      // Add mouse/touch event listeners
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

    // Computer keyboard handling
    document.addEventListener('keydown', (e) => {
      if (e.repeat) return;
      const key = e.key.toLowerCase();
      if (keyMap.hasOwnProperty(key)) {
        const noteOffset = keyMap[key];
        const midiNote = baseOctave * 12 + noteOffset;
        if (!keyboardNotes.has(key)) {
          keyboardNotes.set(key, midiNote);
          noteOn(midiNote, getVelocity());

          // Highlight the key visually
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

        // Remove highlight
        const keyEl = keyboardEl.querySelector(`[data-note="${midiNote}"]`);
        if (keyEl) keyEl.classList.remove('active');
      }
    });

    // sendMidiNoteOn/Off are provided by the mPlug WebView bridge
    if (typeof sendMidiNoteOn === 'undefined') {
      window.sendMidiNoteOn = function(channel, note, velocity) {
        console.log('sendMidiNoteOn(' + channel + ', ' + note + ', ' + velocity + ')');
      };
    }
    if (typeof sendMidiNoteOff === 'undefined') {
      window.sendMidiNoteOff = function(channel, note) {
        console.log('sendMidiNoteOff(' + channel + ', ' + note + ')');
      };
    }

    // Initialize keyboard
    buildKeyboard();
)";
  }

  html << R"(  </script>
</body>
</html>
)";

  return html.str();
}

} // namespace mplug::faust
