# MPlugCli.cmake
# CMake module for creating CLI tool targets

# Check Linux dependencies once at include time (CLI uses CHOC message loop which requires GTK)
if(NOT APPLE AND NOT WIN32)
  if(NOT DEFINED MPLUG_CLI_LINUX_DEPS_CHECKED)
    set(MPLUG_CLI_LINUX_DEPS_CHECKED TRUE CACHE INTERNAL "")
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(_MPLUG_CLI_GTK3 QUIET gtk+-3.0)
      if(_MPLUG_CLI_GTK3_FOUND)
        set(MPLUG_CLI_AVAILABLE TRUE CACHE INTERNAL "")
      else()
        set(MPLUG_CLI_AVAILABLE FALSE CACHE INTERNAL "")
        message(STATUS "CLI targets disabled: gtk+-3.0 not found (required for CHOC message loop)")
      endif()
    else()
      set(MPLUG_CLI_AVAILABLE FALSE CACHE INTERNAL "")
      message(STATUS "CLI targets disabled: pkg-config not found")
    endif()
  endif()
else()
  if(NOT DEFINED MPLUG_CLI_AVAILABLE)
    set(MPLUG_CLI_AVAILABLE TRUE CACHE INTERNAL "")
  endif()
endif()

function(mplug_add_cli target_name)
  # Skip if dependencies not available (Linux without GTK)
  if(NOT MPLUG_CLI_AVAILABLE)
    message(STATUS "Skipping ${target_name} (CLI dependencies not available)")
    return()
  endif()

  cmake_parse_arguments(CLI
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER"
    "SOURCES"
    ${ARGN}
  )

  if(NOT CLI_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_cli: PLUGIN_CLASS is required")
  endif()

  if(NOT CLI_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_cli: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  # Generate the CLI entry point source file
  # Use .mm extension on Apple platforms for Objective-C++ support (required for message loop)
  if(APPLE)
    set(CLI_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_cli_entry.mm")
  else()
    set(CLI_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_cli_entry.cpp")
  endif()

  file(WRITE "${CLI_ENTRY_FILE}"
"// Auto-generated CLI entry point for ${CLI_PLUGIN_CLASS}
#include \"${CLI_PLUGIN_HEADER}\"
#include \"mplug_cli_main.h\"

MPLUG_CLI(${CLI_PLUGIN_CLASS})
")

  # Create executable
  add_executable(${target_name}
    ${CLI_SOURCES}
    ${CLI_ENTRY_FILE}
  )

  target_compile_features(${target_name} PRIVATE cxx_std_20)

  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/cli
  )

  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Output to out/ directory like other targets
  set_target_properties(${target_name} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
  )

  target_compile_definitions(${target_name} PRIVATE
    MPLUG_BUILDING_CLI=1
  )

  # Platform-specific audio/MIDI framework linking for realtime mode
  if(APPLE)
    find_library(COREAUDIO_FRAMEWORK CoreAudio REQUIRED)
    find_library(COREMIDI_FRAMEWORK CoreMIDI REQUIRED)
    find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox REQUIRED)
    find_library(COREFOUNDATION_FRAMEWORK CoreFoundation REQUIRED)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)

    target_link_libraries(${target_name} PRIVATE
      ${COREAUDIO_FRAMEWORK}
      ${COREMIDI_FRAMEWORK}
      ${AUDIOTOOLBOX_FRAMEWORK}
      ${COREFOUNDATION_FRAMEWORK}
      ${APPKIT_FRAMEWORK}
    )

  elseif(WIN32)
    # Windows audio/MIDI libraries
    target_link_libraries(${target_name} PRIVATE
      winmm
      ole32
      oleaut32
      ksuser
      mfplat
      mfuuid
    )

  else()
    # Linux - ALSA for audio, GTK for CHOC message loop
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

    target_include_directories(${target_name} PRIVATE
      ${GTK3_INCLUDE_DIRS}
    )

    target_link_libraries(${target_name} PRIVATE
      ${GTK3_LIBRARIES}
      pthread
      asound
    )
  endif()

endfunction()
