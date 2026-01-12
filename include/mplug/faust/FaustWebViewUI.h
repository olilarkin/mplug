#pragma once

// Faust WebView UI Generator
//
// Generates modern HTML/CSS/JS UIs for Faust DSPs with support for:
// - Knobs (SVG-based with arc indicator)
// - Sliders (horizontal with value display)
// - Menus/dropdowns for enumerated parameters
// - Radio buttons for small option sets
// - Collapsible groups (hgroup/vgroup/tgroup)
// - Virtual keyboard for polyphonic instruments
// - Dark theme with responsive layout

#include <mplug/faust/FaustUIMetadata.h>

#include <string>

namespace mplug
{
namespace faust
{

// Generate complete HTML for a Faust DSP UI
// This creates a self-contained HTML document with embedded CSS and JavaScript
// that can be loaded into a WebView.
//
// @param metadata The extracted UI metadata from the Faust DSP
// @param errorMessage Optional error message to display (e.g., DSP compilation error)
// @return Complete HTML document as a string
std::string generateFaustWebViewHTML(const FaustUIMetadata& metadata, const std::string& errorMessage = "");

// Options for customizing the generated UI
struct WebViewUIOptions
{
  // Color scheme
  std::string backgroundColor = "#1a1a1a";
  std::string surfaceColor = "#2a2a2a";
  std::string borderColor = "#3a3a3a";
  std::string textColor = "#e0e0e0";
  std::string textSecondary = "#a0a0a0";
  std::string accentColor = "#4a9eff";
  std::string accentHover = "#6ab0ff";

  // Layout
  int minParameterWidth = 120;  // Minimum width for parameter controls in grid
  bool showGroupHeaders = true;
  bool collapsibleGroups = false;  // Allow groups to be collapsed

  // Knob options
  int knobSize = 60;           // Diameter in pixels
  bool showKnobValue = true;

  // Virtual keyboard (for polyphonic instruments)
  bool showKeyboard = true;
  int keyboardOctaves = 2;
  int baseOctave = 4;
};

// Generate HTML with custom options
std::string generateFaustWebViewHTML(const FaustUIMetadata& metadata, const WebViewUIOptions& options,
                                     const std::string& errorMessage = "");

} // namespace faust
} // namespace mplug
