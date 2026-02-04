/**
 * Bass Grid Component
 *
 * TB-303 style pattern grid for the bass synthesizer:
 * - 16 steps with note selection
 * - Octave, accent, and slide toggles per step
 * - Visual playhead highlight during playback
 */

import type { McpAppBase } from "./base/mcp-app-base.js";

// Note names
export const NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"] as const;
export type NoteName = (typeof NOTES)[number] | "-";

// Step data structure
export interface StepData {
  note: NoteName;   // Note name or "-" for rest
  octave: number;   // 0, 1, or 2 (relative octave)
  accent: boolean;  // Accent flag
  slide: boolean;   // Slide flag
}

// MIDI note for base octave (C2 = 36)
const BASE_MIDI_NOTE = 36;

/**
 * Bass Grid UI Component
 */
export class BassGrid {
  private container: HTMLElement;
  private mcpApp: McpAppBase;
  private steps: StepData[];
  private currentStep = -1;
  private stepElements: Map<string, HTMLElement> = new Map();

  constructor(container: HTMLElement, mcpApp: McpAppBase) {
    this.container = container;
    this.mcpApp = mcpApp;

    // Initialize default pattern (classic 303 pattern)
    this.steps = [
      { note: "C", octave: 1, accent: false, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: false, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: true, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: false, slide: true },
      { note: "D#", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: false, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: true, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "G", octave: 0, accent: false, slide: true },
      { note: "C", octave: 1, accent: true, slide: false },
      { note: "-", octave: 1, accent: false, slide: false },
      { note: "C", octave: 1, accent: false, slide: false },
    ];

    this.render();
  }

  /**
   * Render the bass grid
   */
  private render(): void {
    this.container.innerHTML = "";
    this.stepElements.clear();

    // Row labels
    const rows = [
      { id: "note", label: "Note" },
      { id: "octave", label: "Oct" },
      { id: "accent", label: "Acc" },
      { id: "slide", label: "Sld" },
    ];

    for (const row of rows) {
      // Row label
      const label = document.createElement("div");
      label.className = `row-label ${row.id}`;
      label.textContent = row.label;
      this.container.appendChild(label);

      // Step cells
      for (let step = 0; step < 16; step++) {
        const cell = document.createElement("div");
        cell.className = `step-cell ${row.id}`;
        cell.dataset.row = row.id;
        cell.dataset.step = String(step);

        if (row.id === "note") {
          this.renderNoteCell(cell, step);
        } else if (row.id === "octave") {
          this.renderOctaveCell(cell, step);
        } else if (row.id === "accent") {
          this.renderToggleCell(cell, step, "accent");
        } else if (row.id === "slide") {
          this.renderToggleCell(cell, step, "slide");
        }

        this.container.appendChild(cell);
        this.stepElements.set(`${row.id}-${step}`, cell);
      }
    }
  }

  /**
   * Render a note selection cell
   */
  private renderNoteCell(cell: HTMLElement, step: number): void {
    const data = this.steps[step];
    cell.textContent = data.note;
    cell.classList.toggle("rest", data.note === "-");
    cell.classList.toggle("active", data.note !== "-");

    cell.addEventListener("click", () => {
      this.cycleNote(step);
    });
  }

  /**
   * Render an octave selection cell
   */
  private renderOctaveCell(cell: HTMLElement, step: number): void {
    const data = this.steps[step];
    cell.textContent = data.note === "-" ? "" : String(data.octave);
    cell.classList.toggle("rest", data.note === "-");

    cell.addEventListener("click", () => {
      if (this.steps[step].note !== "-") {
        this.cycleOctave(step);
      }
    });
  }

  /**
   * Render a toggle cell (accent or slide)
   */
  private renderToggleCell(cell: HTMLElement, step: number, property: "accent" | "slide"): void {
    const data = this.steps[step];
    const isActive = data[property];
    cell.classList.toggle("on", isActive && data.note !== "-");
    cell.classList.toggle("off", !isActive || data.note === "-");
    cell.classList.toggle("rest", data.note === "-");

    cell.addEventListener("click", () => {
      if (this.steps[step].note !== "-") {
        this.toggleProperty(step, property);
      }
    });
  }

  /**
   * Cycle through notes (including rest)
   */
  private cycleNote(step: number): void {
    const current = this.steps[step].note;
    if (current === "-") {
      this.steps[step].note = "C";
    } else {
      const idx = NOTES.indexOf(current as (typeof NOTES)[number]);
      if (idx === NOTES.length - 1) {
        this.steps[step].note = "-";
      } else {
        this.steps[step].note = NOTES[idx + 1];
      }
    }
    this.updateStepVisuals(step);
    this.sendPattern();
  }

  /**
   * Cycle through octaves (0, 1, 2)
   */
  private cycleOctave(step: number): void {
    this.steps[step].octave = (this.steps[step].octave + 1) % 3;
    this.updateStepVisuals(step);
    this.sendPattern();
  }

  /**
   * Toggle accent or slide
   */
  private toggleProperty(step: number, property: "accent" | "slide"): void {
    this.steps[step][property] = !this.steps[step][property];
    this.updateStepVisuals(step);
    this.sendPattern();
  }

  /**
   * Update visuals for a single step
   */
  private updateStepVisuals(step: number): void {
    const data = this.steps[step];

    // Update note cell
    const noteCell = this.stepElements.get(`note-${step}`);
    if (noteCell) {
      noteCell.textContent = data.note;
      noteCell.classList.toggle("rest", data.note === "-");
      noteCell.classList.toggle("active", data.note !== "-");
    }

    // Update octave cell
    const octaveCell = this.stepElements.get(`octave-${step}`);
    if (octaveCell) {
      octaveCell.textContent = data.note === "-" ? "" : String(data.octave);
      octaveCell.classList.toggle("rest", data.note === "-");
    }

    // Update accent cell
    const accentCell = this.stepElements.get(`accent-${step}`);
    if (accentCell) {
      accentCell.classList.toggle("on", data.accent && data.note !== "-");
      accentCell.classList.toggle("off", !data.accent || data.note === "-");
      accentCell.classList.toggle("rest", data.note === "-");
    }

    // Update slide cell
    const slideCell = this.stepElements.get(`slide-${step}`);
    if (slideCell) {
      slideCell.classList.toggle("on", data.slide && data.note !== "-");
      slideCell.classList.toggle("off", !data.slide || data.note === "-");
      slideCell.classList.toggle("rest", data.note === "-");
    }
  }

  /**
   * Send the current pattern to the C++ sequencer via step parameters.
   * Step parameter encoding: bits 0-7 = note (0=rest, 1-128=MIDI+1), bit 8 = accent, bit 9 = slide
   */
  private sendPattern(): void {
    // Get the first step parameter ID (pStep0 = 23 in Chat303 V2)
    // We look it up by name to be robust against parameter ordering changes
    const step0Param = this.mcpApp.getParameterByName("Step");
    if (!step0Param) {
      console.warn("Step parameter not found");
      return;
    }

    const firstStepParamId = step0Param.id;

    // Send each step as a packed parameter value
    for (let i = 0; i < 16; i++) {
      const step = this.steps[i];
      let packedValue = 0;

      if (step.note !== "-") {
        // Calculate MIDI note
        const noteIndex = NOTES.indexOf(step.note as (typeof NOTES)[number]);
        const midiNote = BASE_MIDI_NOTE + step.octave * 12 + noteIndex;

        // Pack: (midiNote + 1) for note value (0 = rest), plus accent and slide bits
        packedValue = (midiNote + 1) | (step.accent ? 0x100 : 0) | (step.slide ? 0x200 : 0);
      }

      this.mcpApp.setParameter(firstStepParamId + i, packedValue);
    }
  }

  /**
   * Parse a pattern string from tool input
   * Format: "C1 - E1a G1s C2as" etc.
   */
  parsePatternString(patternStr: string): void {
    const parts = patternStr.trim().split(/\s+/);

    for (let i = 0; i < Math.min(parts.length, 16); i++) {
      const part = parts[i].trim();

      if (part === "-" || part === "") {
        this.steps[i] = { note: "-", octave: 1, accent: false, slide: false };
        continue;
      }

      // Parse note name (with optional sharp)
      let note: NoteName = "C";
      let restOfStr = part;

      if (part.length >= 2 && part[1] === "#") {
        note = (part[0].toUpperCase() + "#") as NoteName;
        restOfStr = part.slice(2);
      } else if (part.length >= 1) {
        note = part[0].toUpperCase() as NoteName;
        restOfStr = part.slice(1);
      }

      // Validate note
      if (!NOTES.includes(note as (typeof NOTES)[number])) {
        note = "C";
      }

      // Parse octave (first digit)
      let octave = 1;
      const octaveMatch = restOfStr.match(/^(\d)/);
      if (octaveMatch) {
        octave = Math.min(2, Math.max(0, parseInt(octaveMatch[1])));
        restOfStr = restOfStr.slice(1);
      }

      // Parse modifiers
      const accent = restOfStr.includes("a");
      const slide = restOfStr.includes("s");

      this.steps[i] = { note, octave, accent, slide };
    }

    // Update all visuals
    for (let step = 0; step < 16; step++) {
      this.updateStepVisuals(step);
    }

    // Send to worklet
    this.sendPattern();
  }

  /**
   * Get pattern as string (for display/debugging)
   */
  getPatternString(): string {
    return this.steps
      .map((step) => {
        if (step.note === "-") return "-";
        let str = step.note + step.octave;
        if (step.accent) str += "a";
        if (step.slide) str += "s";
        return str;
      })
      .join(" ");
  }

  /**
   * Get current steps array
   */
  getSteps(): StepData[] {
    return [...this.steps];
  }

  /**
   * Set playhead position
   */
  setPlayhead(step: number): void {
    // Remove playhead from previous step
    if (this.currentStep >= 0) {
      for (const row of ["note", "octave", "accent", "slide"]) {
        const cell = this.stepElements.get(`${row}-${this.currentStep}`);
        if (cell) {
          cell.classList.remove("playhead");
        }
      }
    }

    // Add playhead to current step
    this.currentStep = step;
    if (step >= 0) {
      for (const row of ["note", "octave", "accent", "slide"]) {
        const cell = this.stepElements.get(`${row}-${step}`);
        if (cell) {
          cell.classList.add("playhead");
        }
      }
    }
  }

  /**
   * Clear playhead (when stopped)
   */
  clearPlayhead(): void {
    this.setPlayhead(-1);
  }

  /**
   * Initialize pattern and send to worklet
   */
  initialize(): void {
    this.sendPattern();
  }
}
