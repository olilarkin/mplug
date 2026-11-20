# MPlugApp.cmake
# CMake module for creating standalone application targets

# Check Linux dependencies once at include time
if(NOT APPLE AND NOT WIN32)
  if(NOT DEFINED MPLUG_APP_LINUX_DEPS_CHECKED)
    set(MPLUG_APP_LINUX_DEPS_CHECKED TRUE CACHE INTERNAL "")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(_MPLUG_GTK3 QUIET gtk+-3.0)
      pkg_check_modules(_MPLUG_WEBKIT2 QUIET webkit2gtk-4.1)
      if(NOT _MPLUG_WEBKIT2_FOUND)
        pkg_check_modules(_MPLUG_WEBKIT2 QUIET webkit2gtk-4.0)
      endif()
      if(_MPLUG_GTK3_FOUND AND _MPLUG_WEBKIT2_FOUND)
        set(MPLUG_APP_AVAILABLE TRUE CACHE INTERNAL "")
      else()
        set(MPLUG_APP_AVAILABLE FALSE CACHE INTERNAL "")
        if(NOT _MPLUG_GTK3_FOUND)
          message(STATUS "Standalone app targets disabled: gtk+-3.0 not found")
        endif()
        if(NOT _MPLUG_WEBKIT2_FOUND)
          message(STATUS "Standalone app targets disabled: webkit2gtk not found")
        endif()
      endif()
    else()
      set(MPLUG_APP_AVAILABLE FALSE CACHE INTERNAL "")
      message(STATUS "Standalone app targets disabled: pkg-config not found")
    endif()
  endif()
elseif(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  # The standalone app is built on AppKit, so it is macOS-only among Apple platforms
  set(MPLUG_APP_AVAILABLE FALSE CACHE INTERNAL "")
  message(STATUS "Standalone app targets disabled: not available on ${CMAKE_SYSTEM_NAME}")
else()
  if(NOT DEFINED MPLUG_APP_AVAILABLE)
    set(MPLUG_APP_AVAILABLE TRUE CACHE INTERNAL "")
  endif()
endif()

function(mplug_add_app target_name)
  # Skip if dependencies not available (Linux without GTK/WebKit)
  if(NOT MPLUG_APP_AVAILABLE)
    message(STATUS "Skipping ${target_name} (app dependencies not available)")
    return()
  endif()

  cmake_parse_arguments(APP
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;APP_NAME;VERSION;IDENTIFIER"
    "SOURCES"
    ${ARGN}
  )

  if(NOT APP_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_app: PLUGIN_CLASS is required")
  endif()

  if(NOT APP_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_app: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT APP_APP_NAME)
    set(APP_APP_NAME "${APP_PLUGIN_CLASS}")
  endif()

  if(NOT APP_VERSION)
    set(APP_VERSION "1.0.0")
  endif()

  if(NOT APP_IDENTIFIER)
    set(APP_IDENTIFIER "com.mplug.${APP_PLUGIN_CLASS}")
  endif()

  # Generate the app entry point source file
  # Use .mm extension on Apple platforms for Objective-C++ support
  if(APPLE)
    set(APP_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_app_entry.mm")
  else()
    set(APP_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_app_entry.cpp")
  endif()
  file(WRITE "${APP_ENTRY_FILE}"
"// Auto-generated app entry point for ${APP_PLUGIN_CLASS}
#include \"${APP_PLUGIN_HEADER}\"
#include \"mplug_app_main.h\"
#include \"mplug_app_settings.h\"

#include <choc/audio/io/choc_RtAudioPlayer.h>
#include <choc/gui/choc_DesktopWindow.h>
#include <choc/gui/choc_MessageLoop.h>
#include <iostream>

static constexpr const char* kAppName = \"${APP_APP_NAME}\";

int main(int argc, const char* argv[])
{
  using PluginType = ${APP_PLUGIN_CLASS};

  // Mark the process per-monitor DPI-aware before any window is created.
  // Without this, a standalone .exe runs DPI-unaware and Windows bitmap-stretches
  // the whole window (including the WebView2 content) on scaled displays, giving a
  // blurry low-DPI look. Must run before the first HWND exists. No-op off Windows.
  choc::ui::setWindowsDPIAwareness();

  // Parse command line arguments
  auto parsed = mplug::app::parseArguments<PluginType>(argc, argv);

  // Handle early-exit flags
  if (parsed.shouldShowHelp)
  {
    mplug::app::printUsage<PluginType>();
    return 0;
  }

  if (parsed.shouldListParams)
  {
    mplug::app::printParameters<PluginType>();
    return 0;
  }

  // Initialize message loop (required for GUI and RtAudio timer)
  choc::messageloop::initialise();

  // Load saved audio settings (CLI args override saved settings)
  auto audioOptions = parsed.audioOptions;
  auto savedSettings = mplug::app::loadAudioSettings(kAppName);

  if (audioOptions.outputDeviceID.empty())
    audioOptions.outputDeviceID = savedSettings.outputDeviceID;
  if (audioOptions.inputDeviceID.empty())
    audioOptions.inputDeviceID = savedSettings.inputDeviceID;
  if (audioOptions.sampleRate == 0 && savedSettings.sampleRate != 0)
    audioOptions.sampleRate = savedSettings.sampleRate;
  if (audioOptions.blockSize == 0 && savedSettings.blockSize != 0)
    audioOptions.blockSize = savedSettings.blockSize;

  // Handle --list-devices (needs audio player)
  if (parsed.shouldListDevices)
  {
    choc::audio::io::RtAudioMIDIPlayer audioPlayer(audioOptions, nullptr);
    mplug::app::printDevices(audioPlayer);
    return 0;
  }

  if (parsed.hasError)
  {
    std::cerr << parsed.errorMessage << \"\\n\";
    mplug::app::printUsage<PluginType>();
    return 1;
  }

  // Handle --screenshot and --no-io modes (run without audio I/O)
  if (!parsed.screenshotPath.empty() || parsed.noIO)
  {
    parsed.options.screenshotPath = parsed.screenshotPath;
    parsed.options.screenshotDelayMs = parsed.screenshotDelayMs;
    mplug::app::AppAdapter<PluginType> app(parsed.options);
    return app.runNoIO();
  }

  // Disable CHOC's MIDI handling - we use libremidi via MidiManager instead
  audioOptions.shouldOpenMIDIInput = [](const std::string&) { return false; };
  audioOptions.shouldOpenMIDIOutput = [](const std::string&) { return false; };

  // MIDI device settings (passed to AppAdapter)
  mplug::app::AppAdapter<PluginType>::MidiSettings midiSettings;
  midiSettings.inputDevice = savedSettings.midiInputDevice;
  midiSettings.outputDevice = savedSettings.midiOutputDevice;

  // Main loop - restarts when audio settings change
  for (;;)
  {
    // Create audio player with current options (audio-only, MIDI disabled)
    choc::audio::io::RtAudioMIDIPlayer audioPlayer(audioOptions, [](const std::string& message)
    {
      std::cout << \"[Audio] \" << message << \"\\n\";
    });

    // Create and run app with MIDI settings
    mplug::app::AppAdapter<PluginType> app(parsed.options, midiSettings);
    int result = app.run(audioPlayer);

    // Check if restart was requested with new audio settings
    if (app.restartRequested())
    {
      auto newSettings = app.getNewSettings();
      audioOptions.inputDeviceID = newSettings.inputDeviceID;
      audioOptions.outputDeviceID = newSettings.outputDeviceID;
      audioOptions.sampleRate = newSettings.sampleRate;
      audioOptions.blockSize = newSettings.blockSize;
      midiSettings.inputDevice = newSettings.midiInputDevice;
      midiSettings.outputDevice = newSettings.midiOutputDevice;

      // Save settings for next session
      mplug::app::saveAudioSettings(kAppName, newSettings);
      continue;
    }

    return result;
  }
}
")

  # Create the standalone application
  # Note: RtAudioMIDIPlayer is included in the entry point (can only be included once)
  add_executable(${target_name}
    ${APP_SOURCES}
    ${APP_ENTRY_FILE}
  )

  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/app
  )

  # Link CHOC and libremidi
  target_link_libraries(${target_name}
    PRIVATE
      choc
      libremidi
  )

  # Platform-specific configuration
  if(APPLE)
    set_target_properties(${target_name} PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_BUNDLE_NAME "${APP_APP_NAME}"
      MACOSX_BUNDLE_BUNDLE_VERSION "${APP_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${APP_VERSION}"
      MACOSX_BUNDLE_GUI_IDENTIFIER "${APP_IDENTIFIER}"
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${APP_APP_NAME}"
    )

    # Configure Info.plist for macOS bundle
    set(MPLUG_APP_BUNDLE_NAME ${APP_APP_NAME})
    set(MPLUG_APP_BUNDLE_IDENTIFIER ${APP_IDENTIFIER})
    set(MPLUG_APP_VERSION ${APP_VERSION})

    set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/App-Info.plist.in")
    if(NOT EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/App-Info.plist.in")
    endif()

    if(EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-App-Info.plist")
      configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
      )
    endif()

    # Add app icon to bundle
    set(APP_ICON_FILE "${MPLUG_SOURCE_DIR}/cmake/templates/icons/mac.icns")
    if(EXISTS "${APP_ICON_FILE}")
      set_source_files_properties("${APP_ICON_FILE}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
      )
      target_sources(${target_name} PRIVATE "${APP_ICON_FILE}")
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_ICON_FILE "mac.icns"
      )
    endif()

    # Add screenshot capture support
    target_sources(${target_name} PRIVATE
      ${MPLUG_SOURCE_DIR}/src/formats/app/mplug_app_capture_mac.mm
    )

    # Link macOS frameworks for audio/MIDI/GUI/capture
    find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
    find_library(COREMIDI_FRAMEWORK CoreMIDI REQUIRED)
    find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox REQUIRED)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(WEBKIT_FRAMEWORK WebKit REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    find_library(COREGRAPHICS_FRAMEWORK CoreGraphics REQUIRED)

    target_link_libraries(${target_name} PRIVATE
      ${COREAUDIO_FRAMEWORK}
      ${COREMIDI_FRAMEWORK}
      ${AUDIOTOOLBOX_FRAMEWORK}
      ${APPKIT_FRAMEWORK}
      ${WEBKIT_FRAMEWORK}
      ${COREFOUNDATION_FRAMEWORK}
      ${COREGRAPHICS_FRAMEWORK}
    )

    # Ad-hoc codesign the fully-assembled bundle. The linker only signs the
    # Mach-O (Sealed Resources=none), so the Info.plist/icon added afterwards
    # aren't sealed and a quarantined download fails Gatekeeper ("app is
    # damaged"). Re-signing seals the whole bundle. (For distribution, replace
    # this with Developer ID signing + notarization.)
    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:${target_name}>"
      COMMENT "Ad-hoc codesigning ${target_name}.app"
      VERBATIM
    )

  elseif(WIN32)
    # Set the per-config *_<CONFIG> variants too, so multi-config generators
    # (Visual Studio, used for the Windows ARM64/ARM64EC cross-builds) put the
    # .exe straight in out/ rather than out/Release/ — matching the flat layout
    # the single-config Ninja x64 build produces.
    set_target_properties(${target_name} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/out"
      RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/out"
      RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/out"
      RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${APP_APP_NAME}"
    )

    # Link Windows libraries for WASAPI audio and MIDI
    target_link_libraries(${target_name} PRIVATE
      winmm
      ole32
      oleaut32
      ksuser
      mfplat
      mfuuid
    )

    # Screenshot capture (GDI+) and the menu bar (window subclassing from comctl32)
    target_sources(${target_name} PRIVATE
      ${MPLUG_SOURCE_DIR}/src/formats/app/mplug_app_capture_win.cpp
      ${MPLUG_SOURCE_DIR}/src/formats/app/mplug_app_menu_win.cpp
    )
    target_link_libraries(${target_name} PRIVATE gdiplus comctl32)

    # RtAudio/RtMidi (via choc) must build with a consistent Unicode setting,
    # otherwise RtMidi's TCHAR helpers mismatch the Win32 structs (MSVC C2664).
    target_compile_definitions(${target_name} PRIVATE UNICODE _UNICODE)

  else()
    # Linux
    set_target_properties(${target_name} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${APP_APP_NAME}"
    )

    # Find GTK and WebKit for GUI
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
    pkg_check_modules(WEBKIT2 webkit2gtk-4.1)

    if(NOT WEBKIT2_FOUND)
      pkg_check_modules(WEBKIT2 REQUIRED webkit2gtk-4.0)
    endif()

    target_include_directories(${target_name} PRIVATE
      ${GTK3_INCLUDE_DIRS}
      ${WEBKIT2_INCLUDE_DIRS}
    )

    target_link_libraries(${target_name} PRIVATE
      ${GTK3_LIBRARIES}
      ${WEBKIT2_LIBRARIES}
      pthread
      asound
    )

    # Drop choc's JACK backend so there's no libjack build/runtime dependency
    # (ALSA remains). Remove this to enable JACK (and link the jack library).
    target_compile_definitions(${target_name} PRIVATE CHOC_DISABLE_JACK=1)
  endif()

  # Screenshot capture: the generic source provides the portable path helper, plus a
  # capture stub on Linux (the macOS and Windows sources are added in the branches above).
  if(NOT APPLE)
    target_sources(${target_name} PRIVATE
      ${MPLUG_SOURCE_DIR}/src/formats/app/mplug_app_capture_generic.cpp
    )
  endif()

  target_compile_definitions(${target_name} PRIVATE
    MPLUG_BUILDING_APP=1
    MPLUG_APP_NAME="${APP_APP_NAME}"
  )

endfunction()
