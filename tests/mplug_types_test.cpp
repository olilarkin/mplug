#include <catch2/catch_test_macros.hpp>
#include <mplug/mplug_types.h>

using namespace mplug;

// =============================================================================
// ParameterFlags Tests
// =============================================================================

TEST_CASE("ParameterFlags bitwise OR combines flags", "[types][flags]")
{
  constexpr auto combined = ParameterFlags::Automatable | ParameterFlags::Stepped;

  REQUIRE(hasFlag(combined, ParameterFlags::Automatable));
  REQUIRE(hasFlag(combined, ParameterFlags::Stepped));
  REQUIRE_FALSE(hasFlag(combined, ParameterFlags::Hidden));
  REQUIRE_FALSE(hasFlag(combined, ParameterFlags::Bypass));
  REQUIRE_FALSE(hasFlag(combined, ParameterFlags::ReadOnly));
}

TEST_CASE("ParameterFlags bitwise AND extracts flags", "[types][flags]")
{
  constexpr auto combined = ParameterFlags::Automatable | ParameterFlags::Hidden | ParameterFlags::Bypass;
  constexpr auto extracted = combined & ParameterFlags::Hidden;

  REQUIRE(extracted == ParameterFlags::Hidden);
}

TEST_CASE("ParameterFlags None has no flags set", "[types][flags]")
{
  constexpr auto none = ParameterFlags::None;

  REQUIRE_FALSE(hasFlag(none, ParameterFlags::Automatable));
  REQUIRE_FALSE(hasFlag(none, ParameterFlags::Stepped));
  REQUIRE_FALSE(hasFlag(none, ParameterFlags::Hidden));
  REQUIRE_FALSE(hasFlag(none, ParameterFlags::Bypass));
  REQUIRE_FALSE(hasFlag(none, ParameterFlags::ReadOnly));
}

TEST_CASE("ParameterFlags all flags can be combined", "[types][flags]")
{
  constexpr auto all = ParameterFlags::Automatable | ParameterFlags::Stepped |
                       ParameterFlags::Hidden | ParameterFlags::Bypass | ParameterFlags::ReadOnly;

  REQUIRE(hasFlag(all, ParameterFlags::Automatable));
  REQUIRE(hasFlag(all, ParameterFlags::Stepped));
  REQUIRE(hasFlag(all, ParameterFlags::Hidden));
  REQUIRE(hasFlag(all, ParameterFlags::Bypass));
  REQUIRE(hasFlag(all, ParameterFlags::ReadOnly));
}

TEST_CASE("ParameterFlags operations are constexpr", "[types][flags]")
{
  // This test verifies constexpr by using static_assert
  static_assert(hasFlag(ParameterFlags::Automatable, ParameterFlags::Automatable));
  static_assert(!hasFlag(ParameterFlags::None, ParameterFlags::Automatable));
  static_assert((ParameterFlags::Automatable | ParameterFlags::Stepped) != ParameterFlags::None);

  REQUIRE(true);  // If we get here, constexpr evaluation succeeded
}

// =============================================================================
// BusFlags Tests
// =============================================================================

TEST_CASE("BusFlags bitwise OR combines flags", "[types][flags]")
{
  constexpr auto combined = BusFlags::Optional | BusFlags::FlexibleChannels;

  REQUIRE((combined & BusFlags::Optional) != BusFlags::None);
  REQUIRE((combined & BusFlags::FlexibleChannels) != BusFlags::None);
}

TEST_CASE("BusFlags None has no flags set", "[types][flags]")
{
  constexpr auto none = BusFlags::None;

  REQUIRE((none & BusFlags::Optional) == BusFlags::None);
  REQUIRE((none & BusFlags::FlexibleChannels) == BusFlags::None);
}

// =============================================================================
// ParameterInfo Tests
// =============================================================================

TEST_CASE("ParameterInfo default flags are Automatable", "[types][parameter]")
{
  constexpr ParameterInfo info = {
    .name = "Test",
    .shortName = "T",
    .minValue = 0.0,
    .maxValue = 1.0,
    .defaultValue = 0.5
  };

  REQUIRE(info.isAutomatable());
  REQUIRE_FALSE(info.isStepped());
  REQUIRE_FALSE(info.isHidden());
  REQUIRE_FALSE(info.isBypass());
  REQUIRE_FALSE(info.isReadOnly());
}

TEST_CASE("ParameterInfo flag methods work correctly", "[types][parameter]")
{
  constexpr ParameterInfo info = {
    .name = "Hidden Stepped",
    .shortName = "HS",
    .minValue = 0.0,
    .maxValue = 10.0,
    .defaultValue = 5.0,
    .flags = ParameterFlags::Stepped | ParameterFlags::Hidden
  };

  REQUIRE_FALSE(info.isAutomatable());
  REQUIRE(info.isStepped());
  REQUIRE(info.isHidden());
  REQUIRE_FALSE(info.isBypass());
  REQUIRE_FALSE(info.isReadOnly());
}

TEST_CASE("ParameterInfo bypass flag works", "[types][parameter]")
{
  constexpr ParameterInfo info = {
    .name = "Bypass",
    .shortName = "Byp",
    .minValue = 0.0,
    .maxValue = 1.0,
    .defaultValue = 0.0,
    .flags = ParameterFlags::Automatable | ParameterFlags::Bypass | ParameterFlags::Stepped
  };

  REQUIRE(info.isAutomatable());
  REQUIRE(info.isStepped());
  REQUIRE(info.isBypass());
}

TEST_CASE("ParameterInfo readonly flag works", "[types][parameter]")
{
  constexpr ParameterInfo info = {
    .name = "Meter",
    .shortName = "M",
    .minValue = -60.0,
    .maxValue = 0.0,
    .defaultValue = -60.0,
    .flags = ParameterFlags::ReadOnly | ParameterFlags::Hidden
  };

  REQUIRE(info.isReadOnly());
  REQUIRE(info.isHidden());
  REQUIRE_FALSE(info.isAutomatable());
}

TEST_CASE("ParameterInfo getValueString maps values to labels", "[types][parameter]")
{
  static constexpr std::string_view labels[] = {"Off", "Low", "High"};
  constexpr ParameterInfo info = {
    .name = "Mode", .shortName = "M",
    .minValue = 1.0, .maxValue = 3.0, .defaultValue = 1.0,
    .flags = ParameterFlags::Stepped,
    .valueStrings = labels, .valueStringCount = 3
  };

  REQUIRE(info.getValueString(1.0) == "Off");
  REQUIRE(info.getValueString(2.4) == "Low");
  REQUIRE(info.getValueString(2.6) == "High");

  SECTION("out-of-range values have no label")
  {
    REQUIRE(info.getValueString(0.0).empty());
    REQUIRE(info.getValueString(3.6).empty());
    REQUIRE(info.getValueString(1e300).empty());
    REQUIRE(info.getValueString(-1e300).empty());
  }
}

TEST_CASE("ParameterInfo stores unit correctly", "[types][parameter]")
{
  constexpr ParameterInfo dbParam = {
    .name = "Gain", .shortName = "G",
    .minValue = -60.0, .maxValue = 12.0, .defaultValue = 0.0,
    .unit = ParameterUnit::Decibels
  };

  constexpr ParameterInfo hzParam = {
    .name = "Freq", .shortName = "F",
    .minValue = 20.0, .maxValue = 20000.0, .defaultValue = 440.0,
    .unit = ParameterUnit::Hertz
  };

  constexpr ParameterInfo percentParam = {
    .name = "Mix", .shortName = "M",
    .minValue = 0.0, .maxValue = 100.0, .defaultValue = 50.0,
    .unit = ParameterUnit::Percent
  };

  REQUIRE(dbParam.unit == ParameterUnit::Decibels);
  REQUIRE(hzParam.unit == ParameterUnit::Hertz);
  REQUIRE(percentParam.unit == ParameterUnit::Percent);
}

// =============================================================================
// BusInfo Tests
// =============================================================================

TEST_CASE("BusInfo default values", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "Main"
  };

  REQUIRE(info.channelCount == 0);
  REQUIRE(info.type == BusType::Main);
  REQUIRE(info.flags == BusFlags::None);
  REQUIRE_FALSE(info.isOptional());
  REQUIRE_FALSE(info.isFlexible());
  REQUIRE(info.isMain());
  REQUIRE_FALSE(info.isSideChain());
  REQUIRE_FALSE(info.isAux());
}

TEST_CASE("BusInfo stereo main bus", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "Output",
    .channelCount = 2,
    .type = BusType::Main
  };

  REQUIRE(info.channelCount == 2);
  REQUIRE(info.isMain());
  REQUIRE_FALSE(info.isOptional());
}

TEST_CASE("BusInfo sidechain bus", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "Sidechain",
    .channelCount = 2,
    .type = BusType::SideChain,
    .flags = BusFlags::Optional
  };

  REQUIRE(info.isSideChain());
  REQUIRE(info.isOptional());
  REQUIRE_FALSE(info.isMain());
  REQUIRE_FALSE(info.isAux());
}

TEST_CASE("BusInfo aux bus", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "Aux Send",
    .channelCount = 2,
    .type = BusType::Aux,
    .flags = BusFlags::Optional
  };

  REQUIRE(info.isAux());
  REQUIRE(info.isOptional());
  REQUIRE_FALSE(info.isMain());
  REQUIRE_FALSE(info.isSideChain());
}

TEST_CASE("BusInfo flexible channels", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "Flexible",
    .channelCount = 2,
    .type = BusType::Main,
    .flags = BusFlags::FlexibleChannels
  };

  REQUIRE(info.isFlexible());
  REQUIRE_FALSE(info.isOptional());
}

TEST_CASE("BusInfo optional and flexible combined", "[types][bus]")
{
  constexpr BusInfo info = {
    .name = "FlexAux",
    .channelCount = 0,
    .type = BusType::Aux,
    .flags = BusFlags::Optional | BusFlags::FlexibleChannels
  };

  REQUIRE(info.isOptional());
  REQUIRE(info.isFlexible());
  REQUIRE(info.isAux());
}

// =============================================================================
// EditorSize Tests
// =============================================================================

TEST_CASE("EditorSize default values", "[types][editor]")
{
  constexpr EditorSize size = {};

  REQUIRE(size.width == 0);
  REQUIRE(size.height == 0);
}

TEST_CASE("EditorSize custom values", "[types][editor]")
{
  constexpr EditorSize size = {800, 600};

  REQUIRE(size.width == 800);
  REQUIRE(size.height == 600);
}

// =============================================================================
// ParameterUnit Tests
// =============================================================================

TEST_CASE("ParameterUnit enum values", "[types][parameter]")
{
  // Verify all enum values are distinct
  REQUIRE(ParameterUnit::Generic != ParameterUnit::Decibels);
  REQUIRE(ParameterUnit::Decibels != ParameterUnit::Percent);
  REQUIRE(ParameterUnit::Percent != ParameterUnit::Hertz);
  REQUIRE(ParameterUnit::Hertz != ParameterUnit::Milliseconds);
  REQUIRE(ParameterUnit::Milliseconds != ParameterUnit::Seconds);
  REQUIRE(ParameterUnit::Seconds != ParameterUnit::Samples);
  REQUIRE(ParameterUnit::Samples != ParameterUnit::Semitones);
  REQUIRE(ParameterUnit::Semitones != ParameterUnit::Cents);
  REQUIRE(ParameterUnit::Cents != ParameterUnit::Octaves);
  REQUIRE(ParameterUnit::Octaves != ParameterUnit::Pan);
  REQUIRE(ParameterUnit::Pan != ParameterUnit::Ratio);
}

// =============================================================================
// WindowType Tests
// =============================================================================

TEST_CASE("WindowType enum values", "[types][window]")
{
  REQUIRE(WindowType::Unknown != WindowType::Cocoa);
  REQUIRE(WindowType::Cocoa != WindowType::UIKit);
  REQUIRE(WindowType::UIKit != WindowType::Win32);
  REQUIRE(WindowType::Win32 != WindowType::X11);
}

// =============================================================================
// PluginType Tests
// =============================================================================

TEST_CASE("PluginType enum values", "[types][plugin]")
{
  REQUIRE(PluginType::Effect != PluginType::Instrument);
  REQUIRE(PluginType::Instrument != PluginType::MidiEffect);
  REQUIRE(PluginType::MidiEffect != PluginType::Effect);
}

// =============================================================================
// AudioUnitInfo Tests
// =============================================================================

TEST_CASE("AudioUnitInfo struct", "[types][audiounit]")
{
  constexpr AudioUnitInfo info = {
    .type = PluginType::Effect,
    .subtype = 0x67616E65,  // 'gane'
    .manufacturer = 0x4D506C67,  // 'MPlg'
    .identifier = "com.mplug.gain"
  };

  REQUIRE(info.type == PluginType::Effect);
  REQUIRE(info.subtype == 0x67616E65);
  REQUIRE(info.manufacturer == 0x4D506C67);
  REQUIRE(info.identifier == "com.mplug.gain");
}

// =============================================================================
// MidiEvent::fromBytes Tests
// =============================================================================

TEST_CASE("MidiEvent::fromBytes decodes note on", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0x93, 60, 127, 42);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::NoteOn);
  REQUIRE(event->sampleOffset == 42);
  REQUIRE(event->note.channel == 3);
  REQUIRE(event->note.note == 60);
  REQUIRE(event->note.velocity == 1.0f);
}

TEST_CASE("MidiEvent::fromBytes treats note on with velocity 0 as note off", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0x90, 60, 0);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::NoteOff);
  REQUIRE(event->note.note == 60);
  REQUIRE(event->note.velocity == 0.0f);
}

TEST_CASE("MidiEvent::fromBytes decodes note off", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0x8F, 72, 64);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::NoteOff);
  REQUIRE(event->sampleOffset == 0);
  REQUIRE(event->note.channel == 15);
  REQUIRE(event->note.note == 72);
  REQUIRE(event->note.velocity == 64.0f / 127.0f);
}

TEST_CASE("MidiEvent::fromBytes decodes control change", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0xB1, 74, 127);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::ControlChange);
  REQUIRE(event->control.channel == 1);
  REQUIRE(event->control.controller == 74);
  REQUIRE(event->control.value == 1.0f);
}

TEST_CASE("MidiEvent::fromBytes decodes pitch bend", "[types][midi]")
{
  const auto centre = MidiEvent::fromBytes(0xE2, 0x00, 0x40);
  REQUIRE(centre.has_value());
  REQUIRE(centre->type == MidiEvent::Type::PitchBend);
  REQUIRE(centre->pitchBend.channel == 2);
  REQUIRE(centre->pitchBend.value == 0.0f);

  const auto down = MidiEvent::fromBytes(0xE0, 0x00, 0x00);
  REQUIRE(down->pitchBend.value == -1.0f);

  const auto up = MidiEvent::fromBytes(0xE0, 0x7F, 0x7F);
  REQUIRE(up->pitchBend.value == 8191.0f / 8192.0f);
}

TEST_CASE("MidiEvent::fromBytes decodes polyphonic aftertouch", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0xA4, 64, 127);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::Aftertouch);
  REQUIRE(event->aftertouch.channel == 4);
  REQUIRE(event->aftertouch.note == 64);
  REQUIRE(event->aftertouch.pressure == 1.0f);
}

TEST_CASE("MidiEvent::fromBytes decodes channel pressure from its single data byte", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0xD5, 127, 0);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::ChannelPressure);
  REQUIRE(event->channelPressure.channel == 5);
  REQUIRE(event->channelPressure.pressure == 1.0f);
}

TEST_CASE("MidiEvent::fromBytes rejects messages MidiEvent cannot represent", "[types][midi]")
{
  REQUIRE_FALSE(MidiEvent::fromBytes(0xC0, 5, 0).has_value());   // Program change
  REQUIRE_FALSE(MidiEvent::fromBytes(0xF0, 0, 0).has_value());   // SysEx start
  REQUIRE_FALSE(MidiEvent::fromBytes(0xF8, 0, 0).has_value());   // Timing clock
  REQUIRE_FALSE(MidiEvent::fromBytes(0x40, 60, 100).has_value()); // Not a status byte
}

TEST_CASE("MidiEvent::fromBytes ignores the high bit of data bytes", "[types][midi]")
{
  const auto event = MidiEvent::fromBytes(0x90, 0xBC, 0xFF);

  REQUIRE(event.has_value());
  REQUIRE(event->type == MidiEvent::Type::NoteOn);
  REQUIRE(event->note.note == 0x3C);
  REQUIRE(event->note.velocity == 1.0f);
}
