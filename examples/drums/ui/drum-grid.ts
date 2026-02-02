/**
 * Drum Grid Component
 *
 * TR-707 style pattern grid for the drum machine:
 * - 16 steps x 4 drums (Kick, Snare, HiHat, Tom)
 * - Click drum name to trigger sound
 * - Click step cell to toggle on/off
 * - Visual playhead highlight during playback
 */

import type { McpAppBase } from "./base/mcp-app-base.js";

// Drum configuration
export const DRUMS = [
  { name: "kick", label: "K", note: 36, color: "#e74c3c" },
  { name: "snare", label: "S", note: 38, color: "#3498db" },
  { name: "hihat", label: "H", note: 42, color: "#f39c12" },
  { name: "tom", label: "T", note: 48, color: "#9b59b6" },
] as const;

export type DrumName = (typeof DRUMS)[number]["name"];

/**
 * Drum Grid UI Component
 */
export class DrumGrid {
  private container: HTMLElement;
  private mcpApp: McpAppBase;
  private patterns: Record<DrumName, boolean[]>;
  private currentStep = -1;
  private stepCells: Map<string, HTMLElement> = new Map();

  constructor(container: HTMLElement, mcpApp: McpAppBase) {
    this.container = container;
    this.mcpApp = mcpApp;

    // Initialize default patterns
    this.patterns = {
      kick: [true, false, false, false, true, false, false, false, true, false, false, false, true, false, false, false],
      snare: [false, false, false, false, true, false, false, false, false, false, false, false, true, false, false, false],
      hihat: [true, false, true, false, true, false, true, false, true, false, true, false, true, false, true, false],
      tom: [false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false],
    };

    this.render();
  }

  /**
   * Render the drum grid
   */
  private render(): void {
    this.container.innerHTML = "";
    this.stepCells.clear();

    for (const drum of DRUMS) {
      // Drum label (clickable to trigger)
      const label = document.createElement("div");
      label.className = `drum-label ${drum.name}`;
      label.textContent = drum.label;
      label.title = `Click to play ${drum.name}`;
      label.addEventListener("mousedown", () => this.triggerDrum(drum.name, drum.note));
      label.addEventListener("mouseup", () => this.releaseDrum(drum.note));
      label.addEventListener("mouseleave", () => this.releaseDrum(drum.note));
      label.addEventListener("touchstart", (e) => {
        e.preventDefault();
        this.triggerDrum(drum.name, drum.note);
      });
      label.addEventListener("touchend", (e) => {
        e.preventDefault();
        this.releaseDrum(drum.note);
      });
      this.container.appendChild(label);

      // Step cells
      for (let step = 0; step < 16; step++) {
        const cell = document.createElement("div");
        cell.className = `step-cell ${this.patterns[drum.name][step] ? "on" : "off"}`;
        cell.dataset.drum = drum.name;
        cell.dataset.step = String(step);
        cell.addEventListener("click", () => this.toggleStep(drum.name, step));
        this.container.appendChild(cell);
        this.stepCells.set(`${drum.name}-${step}`, cell);
      }
    }
  }

  /**
   * Trigger a drum sound
   */
  private triggerDrum(drum: DrumName, note: number): void {
    this.mcpApp.sendNoteOn(0, note, 0.9);
  }

  /**
   * Release a drum sound
   */
  private releaseDrum(note: number): void {
    this.mcpApp.sendNoteOff(0, note);
  }

  /**
   * Toggle a step on/off
   */
  private toggleStep(drum: DrumName, step: number): void {
    this.patterns[drum][step] = !this.patterns[drum][step];

    // Update visual
    const cell = this.stepCells.get(`${drum}-${step}`);
    if (cell) {
      cell.className = `step-cell ${this.patterns[drum][step] ? "on" : "off"}`;
      if (step === this.currentStep) {
        cell.classList.add("playhead");
      }
    }

    // Send pattern to worklet
    this.mcpApp.setPattern(drum, this.patterns[drum]);
  }

  /**
   * Set all patterns at once (e.g., from tool input)
   */
  setPatterns(patterns: Partial<Record<DrumName, boolean[]>>): void {
    for (const [drum, pattern] of Object.entries(patterns)) {
      if (pattern && drum in this.patterns) {
        this.patterns[drum as DrumName] = pattern.slice(0, 16);
        while (this.patterns[drum as DrumName].length < 16) {
          this.patterns[drum as DrumName].push(false);
        }

        // Update visuals
        for (let step = 0; step < 16; step++) {
          const cell = this.stepCells.get(`${drum}-${step}`);
          if (cell) {
            cell.className = `step-cell ${this.patterns[drum as DrumName][step] ? "on" : "off"}`;
            if (step === this.currentStep) {
              cell.classList.add("playhead");
            }
          }
        }
      }
    }
  }

  /**
   * Get current patterns
   */
  getPatterns(): Record<DrumName, boolean[]> {
    return { ...this.patterns };
  }

  /**
   * Update playhead position
   */
  setPlayhead(step: number): void {
    // Remove playhead from previous step
    if (this.currentStep >= 0) {
      for (const drum of DRUMS) {
        const cell = this.stepCells.get(`${drum.name}-${this.currentStep}`);
        if (cell) {
          cell.classList.remove("playhead");
        }
      }
    }

    // Add playhead to current step
    this.currentStep = step;
    if (step >= 0) {
      for (const drum of DRUMS) {
        const cell = this.stepCells.get(`${drum.name}-${step}`);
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
}
