#pragma once

// Faust UI Metadata Extraction
//
// Comprehensive structures for extracting and representing all Faust UI
// metadata including units, styles (knob/menu/radio), scales, tooltips,
// and hierarchical group layouts.

#include <memory>
#include <string>
#include <variant>
#include <vector>

namespace mplug
{
namespace faust
{

// Style type for a parameter widget
enum class WidgetStyle
{
  Slider,  // Default horizontal/vertical slider
  Knob,    // Rotary knob
  Menu,    // Dropdown menu for enumerated values
  Radio,   // Radio buttons for small option sets
  Button,  // Momentary button
  Toggle,  // Toggle/checkbox
  Numeric  // Number entry field
};

// Scale type for parameter mapping
enum class ScaleType
{
  Linear,       // Default linear mapping
  Logarithmic,  // Log scale (for frequencies, etc.)
  Exponential   // Exp scale
};

// Menu/radio item with label and value
struct MenuItem
{
  std::string label;
  float value;
};

// Complete metadata for a single parameter
struct ParameterMetadata
{
  // Basic info
  std::string label;               // Display name (without metadata)
  std::string path;                // Full Faust path (e.g., "/bell/decay")
  int index = -1;                  // Parameter index in host

  // Value range
  float min = 0.0f;
  float max = 1.0f;
  float defaultValue = 0.0f;
  float step = 0.01f;

  // Display metadata
  std::string unit;                // "dB", "Hz", "s", "%", etc.
  std::string tooltip;             // Description for hover text

  // Widget style
  WidgetStyle style = WidgetStyle::Slider;
  ScaleType scale = ScaleType::Linear;
  std::vector<MenuItem> menuItems; // For Menu/Radio styles

  // Flags
  bool hidden = false;
  bool isButton = false;
  bool isReadOnly = false;

  // Zone pointer for direct DSP access (development mode only)
  float* zone = nullptr;
};

// Group layout type
enum class GroupType
{
  Horizontal,  // hgroup - arrange children horizontally
  Vertical,    // vgroup - arrange children vertically
  Tab          // tgroup - tabbed interface
};

// Forward declaration
struct GroupMetadata;

// Box wrapper to allow recursive variant (GroupMetadata contains variant that references GroupMetadata)
struct GroupBox
{
  std::unique_ptr<GroupMetadata> group;

  GroupBox() = default;
  GroupBox(GroupMetadata g);
  GroupBox(const GroupBox& other);
  GroupBox(GroupBox&&) = default;
  GroupBox& operator=(const GroupBox& other);
  GroupBox& operator=(GroupBox&&) = default;
};

// Element in a group can be either a parameter or a nested group
using GroupElement = std::variant<ParameterMetadata, GroupBox>;

// Metadata for a UI group (hgroup, vgroup, tgroup)
struct GroupMetadata
{
  std::string label;
  GroupType type = GroupType::Vertical;
  std::vector<GroupElement> children;

  // Helper to add a parameter
  void addParameter(ParameterMetadata param) { children.push_back(std::move(param)); }

  // Helper to add a nested group
  void addGroup(GroupMetadata group);
};

// Root metadata for an entire Faust DSP UI
struct FaustUIMetadata
{
  std::string pluginName;
  std::string author;
  std::string version;
  std::string description;

  // Root group contains all parameters and nested groups
  GroupMetadata root;

  // Flat list of all parameters for indexed access
  std::vector<ParameterMetadata*> allParameters;

  // Is this a polyphonic instrument?
  bool isPolyphonic = false;
};

// Parse style metadata string and extract widget style + menu items
// Examples:
//   "knob" -> WidgetStyle::Knob
//   "menu{'Low':0;'Medium':1;'High':2}" -> WidgetStyle::Menu with items
//   "radio{'Off':0;'On':1}" -> WidgetStyle::Radio with items
void parseStyleMetadata(const std::string& styleStr, WidgetStyle& style, std::vector<MenuItem>& menuItems);

// Parse scale metadata
// Examples: "log", "exp"
ScaleType parseScaleMetadata(const std::string& scaleStr);

// Extract clean label from Faust parameter name (strip metadata annotations)
// Example: "[0]Brightness [unit:dB]" -> "Brightness"
std::string extractCleanLabel(const std::string& rawLabel);

// Build full path from group stack
std::string buildPath(const std::vector<std::string>& groupStack, const std::string& paramLabel);

} // namespace faust
} // namespace mplug
