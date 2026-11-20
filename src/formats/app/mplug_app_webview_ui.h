#pragma once

#include <mplug/mplug_plugin.h>

#include <choc/text/choc_HTML.h>

#include <sstream>
#include <string>
#include <string_view>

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

// startupScript is JavaScript to run once the page's own script has loaded
template<Plugin PluginType>
std::string generateAutoUI(std::string_view startupScript = {})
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

    /* Virtual Keyboard Styles */
    .keyboard-container {
      background: rgba(255, 255, 255, 0.05);
      border: 1px solid rgba(255, 255, 255, 0.08);
      border-radius: 10px;
      padding: 14px 16px;
      margin-top: 16px;
    }
    .keyboard-header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      margin-bottom: 12px;
    }
    .keyboard-title {
      font-size: 13px;
      font-weight: 500;
      color: #a0a0a0;
    }
    .keyboard-controls {
      display: flex;
      gap: 8px;
      align-items: center;
    }
    .octave-btn {
      padding: 4px 12px;
      background: rgba(255, 255, 255, 0.1);
      border: 1px solid rgba(255, 255, 255, 0.15);
      border-radius: 4px;
      color: #e0e0e0;
      font-size: 12px;
      cursor: pointer;
    }
    .octave-btn:hover {
      background: rgba(74, 158, 255, 0.3);
    }
    .octave-display {
      font-size: 12px;
      color: #a0a0a0;
      min-width: 60px;
      text-align: center;
    }
    .velocity-container {
      display: flex;
      align-items: center;
      gap: 6px;
    }
    .velocity-label {
      font-size: 11px;
      color: #808080;
    }
    .velocity-slider {
      width: 60px;
    }
    .keyboard {
      display: flex;
      position: relative;
      height: 80px;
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
      background: linear-gradient(to bottom, #fff 0%, #f0f0f0 100%);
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
      bottom: 4px;
      left: 50%;
      transform: translateX(-50%);
      font-size: 8px;
      color: #999;
      pointer-events: none;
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
      // Also use onchange for stepped sliders (fires on release)
      if (info.isStepped())
      {
        slider.setProperty("onchange", "onParamChange(" + std::to_string(i) + ", this.value)");
      }

      auto& valueDisplay = row.addSpan("param-value");
      valueDisplay.setID("value_" + std::to_string(i));
      valueDisplay.addContent(formatParameterValue<PluginType>(info, info.defaultValue));
    }
  }

  // Add virtual keyboard for instrument plugins (no audio input, processes MIDI)
  constexpr bool isInstrument = PluginType::inputBusCount() == 0 && mplug::processesMidi<PluginType>();
  if constexpr (isInstrument)
  {
    auto& keyboardContainer = body.addDiv("keyboard-container");

    auto& header = keyboardContainer.addDiv("keyboard-header");
    header.addSpan("keyboard-title").addContent("Virtual Keyboard");

    auto& controls = header.addDiv("keyboard-controls");
    controls.addChild("button").setProperty("class", "octave-btn").setProperty("onclick", "changeOctave(-1)").addContent("-");
    controls.addSpan("octave-display").setID("octave-display").addContent("C4 - C6");
    controls.addChild("button").setProperty("class", "octave-btn").setProperty("onclick", "changeOctave(1)").addContent("+");

    auto& velContainer = controls.addDiv("velocity-container");
    velContainer.addSpan("velocity-label").addContent("Vel:");
    auto& velSlider = velContainer.addChild("input");
    velSlider.setProperty("type", "range");
    velSlider.setProperty("class", "velocity-slider");
    velSlider.setProperty("id", "velocity-slider");
    velSlider.setProperty("min", "0");
    velSlider.setProperty("max", "1");
    velSlider.setProperty("step", "0.01");
    velSlider.setProperty("value", "0.8");

    keyboardContainer.addDiv("keyboard").setID("keyboard");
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

      // Send parameter change - ensure value is a number
      setParameter(index, Number(value));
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

  // Add keyboard JavaScript for instrument plugins
  if constexpr (isInstrument)
  {
    body.addChild("script").addRawContent(R"(
    // Virtual Keyboard Implementation
    const keyboardEl = document.getElementById('keyboard');
    let baseOctave = 4;
    const activeNotes = new Map();
    const keyboardNotes = new Map();

    const whiteNotes = [0, 2, 4, 5, 7, 9, 11];
    const blackNotes = [1, 3, 6, 8, 10];
    const blackKeyPositions = [0.7, 1.7, 3.7, 4.7, 5.7];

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
        display.textContent = 'C' + baseOctave + ' - C' + (baseOctave + 2);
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

      const numOctaves = 2;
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
          label.textContent = 'C' + (baseOctave + octave);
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
          key.style.left = leftPos + '%';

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
          const keyEl = keyboardEl.querySelector('[data-note="' + midiNote + '"]');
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
        const keyEl = keyboardEl.querySelector('[data-note="' + midiNote + '"]');
        if (keyEl) keyEl.classList.remove('active');
      }
    });

    // External MIDI note display (called from native code)
    const externalNotes = new Set();
    window.externalNoteOn = function(note) {
      if (!keyboardEl) return;
      externalNotes.add(note);
      const keyEl = keyboardEl.querySelector('[data-note="' + note + '"]');
      if (keyEl) keyEl.classList.add('active');
    };
    window.externalNoteOff = function(note) {
      if (!keyboardEl) return;
      externalNotes.delete(note);
      const keyEl = keyboardEl.querySelector('[data-note="' + note + '"]');
      if (keyEl) keyEl.classList.remove('active');
    };

    buildKeyboard();
    )");
  }

  if (!startupScript.empty())
  {
    body.addChild("script").addRawContent(std::string(startupScript));
  }

  return html.toDocument(true);
}

} // namespace mplug::app
