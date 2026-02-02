/**
 * MCP App for Drum Machine - Custom UI
 *
 * TR-707 style pattern grid interface with:
 * - 16-step sequencer grid
 * - Click drum labels to trigger sounds
 * - Click grid cells to toggle steps
 * - Playhead visualization
 * - Transport controls (Play/Stop, Tempo)
 * - Collapsible sound parameters
 */

import {
  McpAppBase,
  formatParameterValue,
  type WClapParameterInfo,
} from "./base/mcp-app-base.js";
import { DrumGrid, type DrumName } from "./drum-grid.js";

// Create the app instance
const mcpApp = new McpAppBase();

// UI components
let drumGrid: DrumGrid | null = null;
let isPlaying = true;
let pendingTempo: number | null = null;
let pendingPatterns: Partial<Record<DrumName, boolean[]>> = {};

// Knob interaction state
let activeKnob: HTMLElement | null = null;
let knobStartY = 0;
let knobStartValue = 0;
let capturedElement: HTMLElement | null = null;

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

  const displayName = param.name.length > 10 ? param.name.slice(0, 9) + "..." : param.name;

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
  activeKnob = null;
}

/**
 * Update the plugin UI with parameters
 */
function updatePluginUI(): void {
  const titleEl = document.getElementById("plugin-title");
  if (titleEl && mcpApp.pluginDescriptor) {
    titleEl.textContent = mcpApp.pluginDescriptor.name;
  }

  // Build parameters UI
  const paramsContainer = document.getElementById("parameters");
  if (paramsContainer) {
    paramsContainer.innerHTML = "";

    // Filter out hidden parameters
    const visibleParams = mcpApp.pluginParameters.filter((p) => !p.isHidden);

    for (const param of visibleParams) {
      if (param.menuItems && param.menuItems.length > 0) {
        // Dropdown for enum parameters
        const paramDiv = document.createElement("div");
        paramDiv.className = "parameter";

        const displayName = param.name.length > 10 ? param.name.slice(0, 9) + "..." : param.name;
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
        // Knob for continuous parameters
        const knobElement = createKnob(param);
        paramsContainer.appendChild(knobElement);
        requestAnimationFrame(() => {
          updateKnobVisual(param.id, param.defaultValue, param.minValue, param.maxValue);
        });
      }
    }

    // Show parameters section if there are visible parameters
    const parametersSection = document.getElementById("parameters-section");
    if (parametersSection && visibleParams.length > 0) {
      parametersSection.style.display = "block";
    }
  }
}

/**
 * Update transport UI based on play state
 */
function updateTransportUI(): void {
  const playBtn = document.getElementById("play-btn");
  const playIcon = document.getElementById("play-icon");
  if (playBtn && playIcon) {
    if (isPlaying) {
      playBtn.classList.add("playing");
      playIcon.innerHTML = "&#9632;"; // Stop square
    } else {
      playBtn.classList.remove("playing");
      playIcon.innerHTML = "&#9654;"; // Play triangle
    }
  }
}

/**
 * Toggle play/stop
 */
function togglePlay(): void {
  isPlaying = !isPlaying;
  mcpApp.setSequencer({ playing: isPlaying });
  updateTransportUI();

  if (!isPlaying && drumGrid) {
    drumGrid.clearPlayhead();
  }
}

/**
 * Update tempo
 */
function setTempo(tempo: number): void {
  mcpApp.setSequencer({ tempo });
  const tempoValue = document.getElementById("tempo-value");
  if (tempoValue) {
    tempoValue.textContent = String(tempo);
  }
}

/**
 * Show an error message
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
  // Show the drum machine UI
  const drumMachineEl = document.getElementById("drum-machine");
  if (drumMachineEl) {
    drumMachineEl.style.display = "block";
  }

  // Create drum grid
  const gridContainer = document.getElementById("drum-grid");
  if (gridContainer) {
    drumGrid = new DrumGrid(gridContainer, mcpApp);

    // Apply any pending patterns from tool calls
    if (Object.keys(pendingPatterns).length > 0) {
      drumGrid.setPatterns(pendingPatterns);
      pendingPatterns = {};
    }

    // Send initial patterns to worklet
    const patterns = drumGrid.getPatterns();
    for (const [drum, pattern] of Object.entries(patterns)) {
      mcpApp.setPattern(drum as DrumName, pattern);
    }
  }

  // Update parameters UI
  updatePluginUI();

  // Start playing by default, use pending tempo if set by tool call
  const initialTempo = pendingTempo ?? 120;
  mcpApp.setSequencer({ playing: true, tempo: initialTempo });

  // Update tempo UI to match
  const tempoSlider = document.getElementById("tempo-slider") as HTMLInputElement;
  const tempoValue = document.getElementById("tempo-value");
  if (tempoSlider) {
    tempoSlider.value = String(initialTempo);
  }
  if (tempoValue) {
    tempoValue.textContent = String(initialTempo);
  }

  updateTransportUI();
});

mcpApp.on("error", (error) => {
  showError(error);
});

mcpApp.on("stepUpdate", (step) => {
  if (drumGrid && isPlaying) {
    drumGrid.setPlayhead(step);
  }
});

mcpApp.on("toolInput", (params) => {
  // Handle pattern updates from tool calls
  const drumNames = ["kick", "snare", "hihat", "tom"] as const;
  const patternUpdates: Partial<Record<DrumName, boolean[]>> = {};

  for (const drum of drumNames) {
    if (typeof params[drum] === "string") {
      patternUpdates[drum] = mcpApp.parsePattern(params[drum] as string);
    }
  }

  if (Object.keys(patternUpdates).length > 0) {
    if (drumGrid) {
      drumGrid.setPatterns(patternUpdates);
    } else {
      // Store for later when grid is created
      pendingPatterns = { ...pendingPatterns, ...patternUpdates };
    }
  }

  // Handle play/stop from tool calls
  if (typeof params["playing"] === "boolean") {
    isPlaying = params["playing"];
    updateTransportUI();
    if (!isPlaying && drumGrid) {
      drumGrid.clearPlayhead();
    }
  }

  // Handle tempo from tool calls
  if (typeof params["tempo"] === "number") {
    const tempo = params["tempo"];
    pendingTempo = tempo;
    mcpApp.setSequencer({ tempo });
    const tempoSlider = document.getElementById("tempo-slider") as HTMLInputElement;
    const tempoValue = document.getElementById("tempo-value");
    if (tempoSlider) {
      tempoSlider.value = String(tempo);
    }
    if (tempoValue) {
      tempoValue.textContent = String(tempo);
    }
  }

  // Update knobs from parameter changes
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

  // Wire up transport controls
  const playBtn = document.getElementById("play-btn");
  if (playBtn) {
    playBtn.addEventListener("click", togglePlay);
  }

  const tempoSlider = document.getElementById("tempo-slider") as HTMLInputElement;
  if (tempoSlider) {
    tempoSlider.addEventListener("input", () => {
      setTempo(parseInt(tempoSlider.value));
    });
  }

  // Wire up collapsible parameters
  const paramsHeader = document.getElementById("parameters-header");
  const paramsContainer = document.getElementById("parameters");
  const paramsToggle = document.getElementById("parameters-toggle");
  if (paramsHeader && paramsContainer && paramsToggle) {
    paramsHeader.addEventListener("click", () => {
      const isExpanded = paramsContainer.classList.toggle("expanded");
      paramsToggle.innerHTML = isExpanded ? "&#9650;" : "&#9660;";
    });
  }

  // Start audio button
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

// Export for debugging
(globalThis as Record<string, unknown>).mcpApp = mcpApp;
(globalThis as Record<string, unknown>).drumGrid = () => drumGrid;
