/**
 * MCP App Client for MPLUG Audio Plugins (Default UI)
 *
 * This is the default UI that uses the McpAppBase for core functionality
 * and provides a generic UI with parameter knobs and virtual keyboard.
 *
 * Custom UIs can import McpAppBase directly and build their own UI.
 */

import {
  McpAppBase,
  formatParameterValue,
  PLUGIN_NAME,
  PLUGIN_IS_TRIGGER_MODE,
  PLUGIN_TRIGGER_PADS,
  DEFAULT_PAD_COLORS,
  DRUM_LABELS,
  type WClapParameterInfo,
} from "./base/mcp-app-base.js";

// Create the app instance
const mcpApp = new McpAppBase();

// UI state
let baseOctave = 4;
const activeNotes = new Map<number, boolean>();
const keyboardNotes = new Map<string, number>();

// Knob interaction state
let activeKnob: HTMLElement | null = null;
let knobStartY = 0;
let knobStartValue = 0;
let capturedElement: HTMLElement | null = null;

// Track active drum pads
const activeDrumPads = new Map<HTMLElement, number>();

let triggerNote = 36;
let isTriggerActive = false;

/**
 * Create a knob SVG element for a parameter
 */
function createKnob(param: WClapParameterInfo): HTMLElement {
  const size = 48;
  const cx = size / 2;
  const cy = size / 2;
  const r = size / 2 - 6;

  const startAngle = (135 * Math.PI) / 180;
  const endAngle = (45 * Math.PI) / 180;
  const x1 = cx + r * Math.cos(startAngle);
  const y1 = cy + r * Math.sin(startAngle);
  const x2 = cx + r * Math.cos(endAngle);
  const y2 = cy + r * Math.sin(endAngle);

  const container = document.createElement("div");
  container.className = "parameter";

  const displayName = param.name.length > 10 ? param.name.slice(0, 9) + "…" : param.name;

  container.innerHTML = `
    <div class="knob-container" data-param-id="${param.id}" data-min="${param.minValue}"
         data-max="${param.maxValue}" data-value="${param.defaultValue}">
      <svg class="knob-svg" viewBox="0 0 ${size} ${size}">
        <path class="knob-bg" d="M ${x1.toFixed(2)} ${y1.toFixed(2)} A ${r} ${r} 0 1 1 ${x2.toFixed(2)} ${y2.toFixed(2)}"/>
        <path class="knob-value-arc" id="knob_arc_${param.id}" d="" data-cx="${cx}" data-cy="${cy}" data-r="${r}"/>
        <circle class="knob-center" cx="${cx}" cy="${cy}" r="${r - 6}"/>
        <circle class="knob-indicator" id="knob_ind_${param.id}" cx="${cx}" cy="${cy - r + 8}" r="2.5"/>
      </svg>
    </div>
    <span class="param-label">${displayName}</span>
    <span class="param-value" id="value_${param.id}">${formatParameterValue(param, param.defaultValue)}</span>
  `;

  updateKnobVisual(param.id, param.defaultValue, param.minValue, param.maxValue);

  return container;
}

/**
 * Update knob arc and indicator visually
 */
function updateKnobVisual(paramId: number, value: number, min: number, max: number): void {
  const arc = document.getElementById(`knob_arc_${paramId}`);
  const ind = document.getElementById(`knob_ind_${paramId}`);
  const knob = document.querySelector(`[data-param-id="${paramId}"].knob-container`) as HTMLElement;

  if (knob) {
    knob.dataset.value = String(value);
  }

  if (arc) {
    const normalized = (value - min) / (max - min);
    const cx = parseFloat(arc.dataset.cx!);
    const cy = parseFloat(arc.dataset.cy!);
    const r = parseFloat(arc.dataset.r!);
    const startAngle = (135 * Math.PI) / 180;
    const currentAngle = ((135 + normalized * 270) * Math.PI) / 180;
    const x1 = cx + r * Math.cos(startAngle);
    const y1 = cy + r * Math.sin(startAngle);
    const x2 = cx + r * Math.cos(currentAngle);
    const y2 = cy + r * Math.sin(currentAngle);
    const largeArc = normalized * 270 > 180 ? 1 : 0;
    arc.setAttribute(
      "d",
      normalized < 0.01
        ? ""
        : `M ${x1.toFixed(2)} ${y1.toFixed(2)} A ${r} ${r} 0 ${largeArc} 1 ${x2.toFixed(2)} ${y2.toFixed(2)}`
    );
  }

  if (ind) {
    const normalized = (value - min) / (max - min);
    const angle = -135 + normalized * 270;
    ind.setAttribute("transform", `rotate(${angle}, 24, 24)`);
  }

  const valueEl = document.getElementById(`value_${paramId}`);
  if (valueEl) {
    const param = mcpApp.pluginParameters.find((p) => p.id === paramId);
    if (param) {
      valueEl.textContent = formatParameterValue(param, value);
    }
  }
}

/**
 * Initialize knob drag handlers
 */
function initKnobDrag(): void {
  document.addEventListener("pointerdown", onKnobPointerDown);
  document.addEventListener("pointermove", onKnobPointerMove);
  document.addEventListener("pointerup", onKnobPointerEnd);
  document.addEventListener("pointercancel", onKnobPointerEnd);
  document.addEventListener("touchstart", onKnobTouchStart, { passive: false });
  document.addEventListener("touchmove", onKnobTouchMove, { passive: false });
  document.addEventListener("touchend", onKnobEnd);
}

function onKnobPointerDown(e: PointerEvent): void {
  const knob = (e.target as HTMLElement).closest(".knob-container") as HTMLElement;
  if (knob) {
    e.preventDefault();
    activeKnob = knob;
    knobStartY = e.clientY;
    knobStartValue = parseFloat(knob.dataset.value!);
    capturedElement = e.target as HTMLElement;
    capturedElement.setPointerCapture(e.pointerId);
  }
}

function onKnobPointerMove(e: PointerEvent): void {
  if (!activeKnob) return;
  const paramId = parseInt(activeKnob.dataset.paramId!);
  const min = parseFloat(activeKnob.dataset.min!);
  const max = parseFloat(activeKnob.dataset.max!);
  const delta = (knobStartY - e.clientY) / 150;
  const newValue = Math.max(min, Math.min(max, knobStartValue + delta * (max - min)));
  updateKnobVisual(paramId, newValue, min, max);
  mcpApp.setParameter(paramId, newValue);
}

function onKnobPointerEnd(e: PointerEvent): void {
  if (capturedElement) {
    capturedElement.releasePointerCapture(e.pointerId);
    capturedElement = null;
  }
  onKnobEnd();
}

function onKnobTouchStart(e: TouchEvent): void {
  const knob = (e.target as HTMLElement).closest(".knob-container") as HTMLElement;
  if (knob) {
    e.preventDefault();
    activeKnob = knob;
    knobStartY = e.touches[0].clientY;
    knobStartValue = parseFloat(knob.dataset.value!);
  }
}

function onKnobTouchMove(e: TouchEvent): void {
  if (!activeKnob) return;
  e.preventDefault();
  const paramId = parseInt(activeKnob.dataset.paramId!);
  const min = parseFloat(activeKnob.dataset.min!);
  const max = parseFloat(activeKnob.dataset.max!);
  const delta = (knobStartY - e.touches[0].clientY) / 150;
  const newValue = Math.max(min, Math.min(max, knobStartValue + delta * (max - min)));
  updateKnobVisual(paramId, newValue, min, max);
  mcpApp.setParameter(paramId, newValue);
}

function onKnobEnd(): void {
  activeKnob = null;
}

/**
 * Update the plugin UI with current state
 */
function updatePluginUI(): void {
  const titleEl = document.getElementById("plugin-title");
  if (titleEl && mcpApp.pluginDescriptor) {
    titleEl.textContent = mcpApp.pluginDescriptor.name;
  }

  const paramsContainer = document.getElementById("parameters");
  if (paramsContainer) {
    paramsContainer.innerHTML = "";

    for (const param of mcpApp.pluginParameters) {
      if (param.isHidden) continue;

      if (param.menuItems && param.menuItems.length > 0) {
        const paramDiv = document.createElement("div");
        paramDiv.className = "parameter";

        const displayName = param.name.length > 10 ? param.name.slice(0, 9) + "…" : param.name;
        const labelSpan = document.createElement("span");
        labelSpan.className = "param-label";
        labelSpan.textContent = displayName;
        paramDiv.appendChild(labelSpan);

        const select = document.createElement("select");
        select.id = `param_${param.id}`;
        select.className = "param-select";

        for (const item of param.menuItems) {
          const option = document.createElement("option");
          option.value = String(item.value);
          option.textContent = item.label;
          if (item.value === param.defaultValue) {
            option.selected = true;
          }
          select.appendChild(option);
        }

        select.addEventListener("change", () => {
          const value = parseFloat(select.value);
          mcpApp.setParameter(param.id, value);
        });
        paramDiv.appendChild(select);
        paramsContainer.appendChild(paramDiv);
      } else {
        const knobElement = createKnob(param);
        paramsContainer.appendChild(knobElement);
        requestAnimationFrame(() => {
          updateKnobVisual(param.id, param.defaultValue, param.minValue, param.maxValue);
        });
      }
    }

    const parametersSection = document.getElementById("parameters-section");
    if (parametersSection && paramsContainer.children.length > 0) {
      parametersSection.style.display = "block";
    }
  }

  const sourceToggle = document.getElementById("source-toggle");
  if (sourceToggle) {
    sourceToggle.style.display = mcpApp.inputChannels > 0 ? "block" : "none";
  }

  const keyboardContainer = document.getElementById("keyboard-container");
  const triggerContainer = document.getElementById("trigger-container");

  if (mcpApp.hasNoteInput && mcpApp.inputChannels === 0) {
    if (PLUGIN_IS_TRIGGER_MODE) {
      if (keyboardContainer) keyboardContainer.style.display = "none";
      if (triggerContainer) {
        triggerContainer.style.display = "block";
        buildTriggerUI();
      }
    } else {
      if (triggerContainer) triggerContainer.style.display = "none";
      if (keyboardContainer) {
        keyboardContainer.style.display = "block";
        buildKeyboard();
      }
    }
  } else {
    if (keyboardContainer) keyboardContainer.style.display = "none";
    if (triggerContainer) triggerContainer.style.display = "none";
  }
}

/**
 * Build the virtual keyboard UI
 */
function buildKeyboard(): void {
  const keyboardEl = document.getElementById("keyboard");
  if (!keyboardEl) return;

  keyboardEl.innerHTML = "";

  const whiteNotes = [0, 2, 4, 5, 7, 9, 11];
  const blackNotes = [1, 3, 6, 8, 10];
  const blackKeyPositions = [0.7, 1.7, 3.7, 4.7, 5.7];

  const numOctaves = 2;
  const totalWhiteKeys = numOctaves * 7 + 1;

  for (let i = 0; i < totalWhiteKeys; i++) {
    const octave = Math.floor(i / 7);
    const noteInOctave = whiteNotes[i % 7] || 0;
    const midiNote = (baseOctave + octave) * 12 + noteInOctave;

    const key = document.createElement("div");
    key.className = "white-key";
    key.dataset.note = String(midiNote);

    if (i % 7 === 0) {
      const label = document.createElement("span");
      label.className = "key-label";
      label.textContent = `C${baseOctave + octave}`;
      key.appendChild(label);
    }

    key.addEventListener("mousedown", handleKeyDown);
    key.addEventListener("mouseup", handleKeyUp);
    key.addEventListener("mouseleave", handleKeyUp);
    key.addEventListener("touchstart", handleTouchStart);
    key.addEventListener("touchend", handleTouchEnd);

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

      const key = document.createElement("div");
      key.className = "black-key";
      key.dataset.note = String(midiNote);
      key.style.left = `${leftPos}%`;

      key.addEventListener("mousedown", handleKeyDown);
      key.addEventListener("mouseup", handleKeyUp);
      key.addEventListener("mouseleave", handleKeyUp);
      key.addEventListener("touchstart", handleTouchStart);
      key.addEventListener("touchend", handleTouchEnd);

      keyboardEl.appendChild(key);
    }
  }

  updateOctaveDisplay();
}

/**
 * Build the trigger button UI
 */
function buildTriggerUI(): void {
  const triggerBtn = document.getElementById("trigger-btn") as HTMLButtonElement;
  const drumPadsContainer = document.getElementById("drum-pads");

  if (PLUGIN_TRIGGER_PADS.length > 0 && drumPadsContainer) {
    drumPadsContainer.innerHTML = "";

    PLUGIN_TRIGGER_PADS.forEach((pad, index) => {
      const button = document.createElement("button");
      button.className = "drum-pad";
      button.dataset.note = String(pad.note);
      const labelLower = pad.label.toLowerCase();
      button.textContent = DRUM_LABELS[labelLower] || pad.label.charAt(0).toUpperCase();
      button.title = pad.label;

      const color = pad.color || DEFAULT_PAD_COLORS[index % DEFAULT_PAD_COLORS.length];
      button.style.background = color;

      button.addEventListener("mousedown", handleDrumPadDown);
      button.addEventListener("mouseup", handleDrumPadUp);
      button.addEventListener("mouseleave", handleDrumPadUp);
      button.addEventListener("touchstart", handleDrumPadDown);
      button.addEventListener("touchend", handleDrumPadUp);

      drumPadsContainer.appendChild(button);
    });

    drumPadsContainer.style.display = "grid";
    if (triggerBtn) triggerBtn.style.display = "none";
    return;
  }

  if (triggerBtn) {
    triggerBtn.addEventListener("mousedown", handleTriggerDown);
    triggerBtn.addEventListener("mouseup", handleTriggerUp);
    triggerBtn.addEventListener("mouseleave", handleTriggerUp);
    triggerBtn.addEventListener("touchstart", handleTriggerDown);
    triggerBtn.addEventListener("touchend", handleTriggerUp);
  }
}

function handleDrumPadDown(e: Event): void {
  e.preventDefault();
  const target = e.target as HTMLElement;
  const note = parseInt(target.dataset.note || "36");

  if (!activeDrumPads.has(target)) {
    activeDrumPads.set(target, note);
    target.classList.add("active");
    mcpApp.sendNoteOn(0, note, getVelocity());
  }
}

function handleDrumPadUp(e: Event): void {
  e.preventDefault();
  const target = e.target as HTMLElement;
  const note = activeDrumPads.get(target);

  if (note !== undefined) {
    activeDrumPads.delete(target);
    target.classList.remove("active");
    mcpApp.sendNoteOff(0, note);
  }
}

function handleTriggerDown(e: Event): void {
  e.preventDefault();
  if (isTriggerActive) return;

  isTriggerActive = true;
  const triggerBtn = document.getElementById("trigger-btn");
  if (triggerBtn) triggerBtn.classList.add("active");

  mcpApp.sendNoteOn(0, triggerNote, getVelocity());
}

function handleTriggerUp(e: Event): void {
  e.preventDefault();
  if (!isTriggerActive) return;

  isTriggerActive = false;
  const triggerBtn = document.getElementById("trigger-btn");
  if (triggerBtn) triggerBtn.classList.remove("active");

  mcpApp.sendNoteOff(0, triggerNote);
}

function handleKeyDown(e: Event): void {
  e.preventDefault();
  const target = e.target as HTMLElement;
  const note = parseInt(target.dataset.note || "0");
  if (!activeNotes.has(note)) {
    activeNotes.set(note, true);
    target.classList.add("active");
    mcpApp.sendNoteOn(0, note, getVelocity());
  }
}

function handleKeyUp(e: Event): void {
  const target = e.target as HTMLElement;
  const note = parseInt(target.dataset.note || "0");
  if (activeNotes.has(note)) {
    activeNotes.delete(note);
    target.classList.remove("active");
    mcpApp.sendNoteOff(0, note);
  }
}

function handleTouchStart(e: Event): void {
  e.preventDefault();
  handleKeyDown(e);
}

function handleTouchEnd(e: Event): void {
  e.preventDefault();
  handleKeyUp(e);
}

function releaseAllNotes(): void {
  for (const [note] of activeNotes) {
    mcpApp.sendNoteOff(0, note);
    const keyEl = document.querySelector(`[data-note="${note}"]`);
    if (keyEl) keyEl.classList.remove("active");
  }
  activeNotes.clear();
}

document.addEventListener("mouseup", () => {
  if (activeNotes.size > 0) {
    releaseAllNotes();
  }
});

document.addEventListener("touchend", () => {
  if (activeNotes.size > 0) {
    releaseAllNotes();
  }
});

document.addEventListener("mouseleave", () => {
  if (activeNotes.size > 0) {
    releaseAllNotes();
  }
});

function getVelocity(): number {
  const slider =
    (document.getElementById("velocity-slider") as HTMLInputElement) ||
    (document.getElementById("velocity-slider-trigger") as HTMLInputElement);
  return slider ? parseFloat(slider.value) : 0.8;
}

function changeOctave(delta: number): void {
  const newOctave = baseOctave + delta;
  if (newOctave >= 0 && newOctave <= 8) {
    baseOctave = newOctave;
    buildKeyboard();
  }
}

function updateOctaveDisplay(): void {
  const display = document.getElementById("octave-display");
  if (display) {
    display.textContent = `C${baseOctave} - C${baseOctave + 2}`;
  }
}

// Computer keyboard MIDI mapping
const keyMap: Record<string, number> = {
  a: 0,
  w: 1,
  s: 2,
  e: 3,
  d: 4,
  f: 5,
  t: 6,
  g: 7,
  y: 8,
  h: 9,
  u: 10,
  j: 11,
  k: 12,
  o: 13,
  l: 14,
  p: 15,
  ";": 16,
  "'": 17,
};

document.addEventListener("keydown", (e) => {
  if (e.repeat) return;
  const key = e.key.toLowerCase();
  if (keyMap[key] !== undefined) {
    const noteOffset = keyMap[key];
    const midiNote = baseOctave * 12 + noteOffset;
    if (!keyboardNotes.has(key)) {
      keyboardNotes.set(key, midiNote);
      mcpApp.sendNoteOn(0, midiNote, getVelocity());
      const keyEl = document.querySelector(`[data-note="${midiNote}"]`);
      if (keyEl) keyEl.classList.add("active");
    }
  }
});

document.addEventListener("keyup", (e) => {
  const key = e.key.toLowerCase();
  if (keyboardNotes.has(key)) {
    const midiNote = keyboardNotes.get(key)!;
    keyboardNotes.delete(key);
    mcpApp.sendNoteOff(0, midiNote);
    const keyEl = document.querySelector(`[data-note="${midiNote}"]`);
    if (keyEl) keyEl.classList.remove("active");
  }
});

/**
 * Show an error message to the user
 */
function showError(message: string): void {
  const errorEl = document.getElementById("error-message");
  if (errorEl) {
    errorEl.textContent = message;
    errorEl.style.display = "block";
  }
}

// Subscribe to McpAppBase events
mcpApp.on("initialized", () => {
  updatePluginUI();
});

mcpApp.on("error", (error) => {
  showError(error);
});

mcpApp.on("toolInput", (params) => {
  // Update UI from tool input parameters
  for (const [key, value] of Object.entries(params)) {
    const param = mcpApp.getParameterByName(key);
    if (param && typeof value === "number") {
      const clampedValue = Math.max(param.minValue, Math.min(param.maxValue, value));
      const selectElement = document.getElementById(`param_${param.id}`) as HTMLSelectElement;
      const knobContainer = document.querySelector(`[data-param-id="${param.id}"].knob-container`) as HTMLElement;

      if (selectElement && selectElement.tagName === "SELECT") {
        selectElement.value = String(clampedValue);
      } else if (knobContainer) {
        updateKnobVisual(param.id, clampedValue, param.minValue, param.maxValue);
      }
    }
  }
});

// Initialize when DOM is ready
document.addEventListener("DOMContentLoaded", async () => {
  await mcpApp.loadPluginConfig();
  initKnobDrag();

  const octaveDownBtn = document.getElementById("octave-down-btn");
  const octaveUpBtn = document.getElementById("octave-up-btn");
  if (octaveDownBtn) octaveDownBtn.addEventListener("click", () => changeOctave(-1));
  if (octaveUpBtn) octaveUpBtn.addEventListener("click", () => changeOctave(1));

  const sourceToggleBtn = document.getElementById("source-toggle-btn");
  if (sourceToggleBtn) {
    sourceToggleBtn.addEventListener("click", async () => {
      try {
        const isOscillator = await mcpApp.toggleAudioSource();
        sourceToggleBtn.textContent = isOscillator ? "Use Microphone" : "Use Test Tone";
      } catch (error) {
        showError("Microphone access denied");
      }
    });
  }

  const startBtn = document.getElementById("start-btn");
  const startContainer = document.getElementById("start-container");
  if (startBtn && startContainer) {
    startBtn.addEventListener("click", async () => {
      startBtn.textContent = "Loading...";
      startBtn.setAttribute("disabled", "true");
      try {
        await mcpApp.initializeAudio();
        startContainer.style.display = "none";
      } catch (error) {
        console.error("Failed to initialize audio:", error);
        showError("Failed to initialize audio: " + (error as Error).message);
        startBtn.textContent = "Retry";
        startBtn.removeAttribute("disabled");
      }
    });
  }

  await mcpApp.connect();
});

// Export functions for external use
(globalThis as Record<string, unknown>).mcpApp = mcpApp;
(globalThis as Record<string, unknown>).changeOctave = changeOctave;
