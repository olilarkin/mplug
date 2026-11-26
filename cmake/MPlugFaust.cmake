# MPlugFaust.cmake
# CMake functions for Faust DSP plugin support in mPlug
#
# This module provides:
# - Detection of Faust compiler and library
# - Automatic download of pre-built libfaust from GitHub releases
# - mplug_add_faust_plugin() function for creating Faust-based plugins
# - Support for development mode (interpreter with hot-reload)
# - Support for production mode (compiled C++ at build time)

include_guard()

# Include MPlugPlugin for mplug_add_plugin function and format-specific modules
include(MPlugPlugin)

#######################################
# Pre-built library download option
#######################################

option(MPLUG_FAUST_USE_PREBUILT "Download pre-built libfaust from GitHub releases (Apple platforms)" ON)
set(MPLUG_FAUST_VERSION "1.0.0" CACHE STRING "faust-builder release version to download")
set(MPLUG_FAUST_REPO "iPlug2/faust-builder" CACHE STRING "GitHub repository for pre-built libfaust")

# Download pre-built libfaust if enabled and on Apple platform. There is no pre-built
# library for Windows or Linux: install Faust (with the interpreter backend) and it is
# found below, or set FAUST_LIBRARY and FAUST_INCLUDE_DIR.
if(MPLUG_FAUST_USE_PREBUILT AND APPLE AND NOT FAUST_LIBRARY)
  include(FetchContent)

  set(FAUST_PREBUILT_URL "https://github.com/${MPLUG_FAUST_REPO}/releases/download/v${MPLUG_FAUST_VERSION}/LibFaust.xcframework.zip")

  message(STATUS "Downloading pre-built libfaust v${MPLUG_FAUST_VERSION} from ${MPLUG_FAUST_REPO}...")

  FetchContent_Declare(
    libfaust_prebuilt
    URL ${FAUST_PREBUILT_URL}
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )

  FetchContent_MakeAvailable(libfaust_prebuilt)

  # Select platform-specific library from XCFramework
  # Note: XCFramework library names are platform-prefixed (e.g., macos_libfaust.a)
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    if(CMAKE_OSX_SYSROOT MATCHES ".*Simulator.*")
      set(_FAUST_PLATFORM_DIR "ios-arm64-simulator")
      set(_FAUST_LIB_NAME "ios_sim_libfaust.a")
    else()
      set(_FAUST_PLATFORM_DIR "ios-arm64")
      set(_FAUST_LIB_NAME "ios_libfaust.a")
    endif()
  elseif(CMAKE_SYSTEM_NAME STREQUAL "visionOS" OR CMAKE_SYSTEM_NAME STREQUAL "xrOS")
    set(_FAUST_PLATFORM_DIR "xros-arm64")
    set(_FAUST_LIB_NAME "xros_libfaust.a")
  else()
    # macOS - use universal binary
    set(_FAUST_PLATFORM_DIR "macos-arm64_x86_64")
    set(_FAUST_LIB_NAME "macos_libfaust.a")
  endif()

  set(FAUST_LIBRARY "${libfaust_prebuilt_SOURCE_DIR}/${_FAUST_PLATFORM_DIR}/${_FAUST_LIB_NAME}" CACHE FILEPATH "Faust library" FORCE)
  set(FAUST_INCLUDE_DIR "${libfaust_prebuilt_SOURCE_DIR}/${_FAUST_PLATFORM_DIR}/Headers" CACHE PATH "Faust include directory" FORCE)

  message(STATUS "Using pre-built libfaust: ${FAUST_LIBRARY}")
  message(STATUS "Using pre-built Faust headers: ${FAUST_INCLUDE_DIR}")
endif()

#######################################
# Find Faust compiler and library
#######################################

# Find Faust compiler (needed for production mode)
find_program(FAUST_EXECUTABLE faust
  HINTS
    /usr/local/bin
    /opt/homebrew/bin
    $ENV{FAUST_PATH}/bin
    "$ENV{ProgramFiles}/Faust/bin"
  DOC "Faust compiler executable"
)

# Find libfaust (for interpreter mode) - if not already set by pre-built download
if(NOT FAUST_LIBRARY)
  find_library(FAUST_LIBRARY
    NAMES faust libfaust LibFaust
    HINTS
      /usr/local/lib
      /opt/homebrew/lib
      $ENV{FAUST_PATH}/lib
      "$ENV{ProgramFiles}/Faust/lib"
    DOC "Faust library"
  )
endif()

# Find Faust include directory - if not already set by pre-built download
if(NOT FAUST_INCLUDE_DIR)
  find_path(FAUST_INCLUDE_DIR
    NAMES faust/dsp/interpreter-dsp.h
    HINTS
      /usr/local/include
      /opt/homebrew/include
      $ENV{FAUST_PATH}/include
      "$ENV{ProgramFiles}/Faust/include"
      ${CMAKE_CURRENT_SOURCE_DIR}/../faust/architecture
    DOC "Faust include directory"
  )
endif()

# Find Faust library path (for DSP libraries like stdfaust.lib)
find_path(FAUST_LIBRARY_PATH
  NAMES stdfaust.lib
  HINTS
    /usr/local/share/faust
    /opt/homebrew/share/faust
    $ENV{FAUST_PATH}/share/faust
    "$ENV{ProgramFiles}/Faust/share/faust"
    ${CMAKE_CURRENT_SOURCE_DIR}/../faust/libraries
  DOC "Faust DSP library path"
)

# Report what we found
if(FAUST_EXECUTABLE)
  message(STATUS "Found Faust compiler: ${FAUST_EXECUTABLE}")
else()
  message(STATUS "Faust compiler not found - production mode unavailable")
endif()

if(FAUST_LIBRARY AND FAUST_INCLUDE_DIR)
  message(STATUS "Found libfaust: ${FAUST_LIBRARY}")
  message(STATUS "Found Faust includes: ${FAUST_INCLUDE_DIR}")
else()
  message(STATUS "libfaust not found - development mode unavailable")
endif()

if(FAUST_LIBRARY_PATH)
  message(STATUS "Found Faust libraries: ${FAUST_LIBRARY_PATH}")
endif()

# Create imported target for Faust library
if(FAUST_LIBRARY AND FAUST_INCLUDE_DIR AND NOT TARGET Faust::faust)
  add_library(Faust::faust UNKNOWN IMPORTED)
  set_target_properties(Faust::faust PROPERTIES
    IMPORTED_LOCATION "${FAUST_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${FAUST_INCLUDE_DIR}"
  )
endif()

# Create mplug_faust library (if libfaust is available)
function(_mplug_create_faust_library)
  if(TARGET mplug_faust)
    return()
  endif()

  if(NOT FAUST_LIBRARY OR NOT FAUST_INCLUDE_DIR)
    message(WARNING "Cannot create mplug_faust library: libfaust not found")
    return()
  endif()

  # Platform-specific editor sources
  set(FAUST_EDITOR_SOURCES "")
  if(APPLE)
    list(APPEND FAUST_EDITOR_SOURCES ${MPLUG_SOURCE_DIR}/src/faust/mplug_faust_editor_mac.mm)
  elseif(WIN32)
    list(APPEND FAUST_EDITOR_SOURCES ${MPLUG_SOURCE_DIR}/src/faust/mplug_faust_editor_win.cpp)
  endif()

  add_library(mplug_faust STATIC
    ${MPLUG_SOURCE_DIR}/src/faust/mplug_faust_interpreter.cpp
    ${MPLUG_SOURCE_DIR}/src/faust/mplug_faust_webview.cpp
    ${MPLUG_SOURCE_DIR}/src/faust/FaustUIMetadata.cpp
    ${MPLUG_SOURCE_DIR}/src/faust/FaustWebViewUI.cpp
    ${FAUST_EDITOR_SOURCES}
  )

  target_include_directories(mplug_faust
    PUBLIC
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/include/mplug/faust
      ${MPLUG_SOURCE_DIR}/src/faust
      ${FAUST_INCLUDE_DIR}
  )

  target_link_libraries(mplug_faust
    PUBLIC
      Faust::faust
      choc
  )

  # macOS frameworks needed by libfaust and WebView
  if(APPLE)
    target_link_libraries(mplug_faust
      PRIVATE
        "-framework CoreFoundation"
        "-framework CoreServices"
        "-framework Cocoa"
        "-framework WebKit"
    )
  elseif(WIN32)
    # libfaust fetches DSP sources given as URLs, which uses Winsock
    target_link_libraries(mplug_faust PUBLIC ws2_32)
  endif()

  target_compile_definitions(mplug_faust
    PUBLIC
      MPLUG_FAUST_AVAILABLE=1
  )
endfunction()

# mplug_add_faust_plugin - Creates a Faust-based plugin with all format targets
#
# Usage:
#   mplug_add_faust_plugin(FaustEffect
#     DSP_FILE src/effect.dsp
#     PLUGIN_ID "com.example.fausteffect"
#     AU_SUBTYPE "fxEf"
#     MODE DEVELOPMENT
#     MAX_PARAMETERS 64
#     LIBRARY_PATHS "/path/to/faust/libraries"
#   )
#
# Parameters:
#   DSP_FILE       - Path to .dsp file (required)
#   PLUGIN_ID      - Reverse-domain identifier (required)
#   AU_SUBTYPE     - AudioUnit 4-char subtype code (required)
#   MODE           - DEVELOPMENT (interpreter) or PRODUCTION (compiled) (default: DEVELOPMENT)
#   MAX_PARAMETERS - Maximum parameter count (default: 64)
#   LIBRARY_PATHS  - Additional Faust library paths
#   AU_TYPE        - AudioUnit type: "aufx" (effect), "aumu" (instrument), "aumi" (MIDI) (default: "aufx")
#   CLAP_DESCRIPTION - Plugin description for CLAP
#   CLAP_FEATURES  - List of CLAP features
#   VST3_CATEGORY  - VST3 category string
#   APP_NAME       - Standalone app name
#   VENDOR         - Vendor name
#   VERSION        - Plugin version
#   INPUT_CHANNELS - Number of input channels (default: 2, use 0 for instruments)
#   OUTPUT_CHANNELS - Number of output channels (default: 2)
#
function(mplug_add_faust_plugin target_name)
  cmake_parse_arguments(FAUST
    ""
    "DSP_FILE;PLUGIN_ID;AU_SUBTYPE;AUV3_SUBTYPE;AU_TYPE;MODE;MAX_PARAMETERS;CLAP_DESCRIPTION;VST3_CATEGORY;APP_NAME;VENDOR;VERSION;INPUT_CHANNELS;OUTPUT_CHANNELS"
    "LIBRARY_PATHS;CLAP_FEATURES"
    ${ARGN}
  )

  # Validate required arguments
  if(NOT FAUST_DSP_FILE)
    message(FATAL_ERROR "mplug_add_faust_plugin: DSP_FILE is required")
  endif()

  if(NOT FAUST_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_faust_plugin: PLUGIN_ID is required")
  endif()

  if(NOT FAUST_AU_SUBTYPE)
    message(FATAL_ERROR "mplug_add_faust_plugin: AU_SUBTYPE is required")
  endif()

  # Set defaults
  if(NOT FAUST_MODE)
    set(FAUST_MODE "DEVELOPMENT")
  endif()

  if(NOT FAUST_MAX_PARAMETERS)
    set(FAUST_MAX_PARAMETERS 64)
  endif()

  if(NOT FAUST_VERSION)
    set(FAUST_VERSION "1.0.0")
  endif()

  if(NOT FAUST_VENDOR)
    set(FAUST_VENDOR "MPlug")
  endif()

  if(NOT FAUST_CLAP_FEATURES)
    set(FAUST_CLAP_FEATURES "audio-effect")
  endif()

  if(NOT FAUST_VST3_CATEGORY)
    set(FAUST_VST3_CATEGORY "Fx")
  endif()

  if(NOT FAUST_APP_NAME)
    set(FAUST_APP_NAME "${target_name}")
  endif()

  if(NOT FAUST_AUV3_SUBTYPE)
    set(FAUST_AUV3_SUBTYPE "${FAUST_AU_SUBTYPE}")
  endif()

  if(NOT FAUST_AU_TYPE)
    set(FAUST_AU_TYPE "aufx")
  endif()

  # Use DEFINED to handle 0 correctly (0 is valid but falsy in CMake)
  if(NOT DEFINED FAUST_INPUT_CHANNELS OR "${FAUST_INPUT_CHANNELS}" STREQUAL "")
    set(FAUST_INPUT_CHANNELS 2)
  endif()

  if(NOT DEFINED FAUST_OUTPUT_CHANNELS OR "${FAUST_OUTPUT_CHANNELS}" STREQUAL "")
    set(FAUST_OUTPUT_CHANNELS 2)
  endif()

  # Add default Faust library path
  if(FAUST_LIBRARY_PATH)
    list(APPEND FAUST_LIBRARY_PATHS "${FAUST_LIBRARY_PATH}")
  endif()

  # Resolve DSP file path
  if(NOT IS_ABSOLUTE "${FAUST_DSP_FILE}")
    set(FAUST_DSP_FILE "${CMAKE_CURRENT_SOURCE_DIR}/${FAUST_DSP_FILE}")
  endif()

  # Check DSP file exists
  if(NOT EXISTS "${FAUST_DSP_FILE}")
    message(FATAL_ERROR "mplug_add_faust_plugin: DSP_FILE not found: ${FAUST_DSP_FILE}")
  endif()

  # Determine mode and create targets
  if(FAUST_MODE STREQUAL "PRODUCTION")
    _mplug_faust_production_mode(${target_name}
      DSP_FILE "${FAUST_DSP_FILE}"
      PLUGIN_ID "${FAUST_PLUGIN_ID}"
      AU_SUBTYPE "${FAUST_AU_SUBTYPE}"
      AUV3_SUBTYPE "${FAUST_AUV3_SUBTYPE}"
      AU_TYPE "${FAUST_AU_TYPE}"
      MAX_PARAMETERS ${FAUST_MAX_PARAMETERS}
      VERSION "${FAUST_VERSION}"
      VENDOR "${FAUST_VENDOR}"
      CLAP_DESCRIPTION "${FAUST_CLAP_DESCRIPTION}"
      CLAP_FEATURES ${FAUST_CLAP_FEATURES}
      VST3_CATEGORY "${FAUST_VST3_CATEGORY}"
      APP_NAME "${FAUST_APP_NAME}"
      LIBRARY_PATHS ${FAUST_LIBRARY_PATHS}
      INPUT_CHANNELS ${FAUST_INPUT_CHANNELS}
      OUTPUT_CHANNELS ${FAUST_OUTPUT_CHANNELS}
    )
  else()
    _mplug_faust_development_mode(${target_name}
      DSP_FILE "${FAUST_DSP_FILE}"
      PLUGIN_ID "${FAUST_PLUGIN_ID}"
      AU_SUBTYPE "${FAUST_AU_SUBTYPE}"
      AUV3_SUBTYPE "${FAUST_AUV3_SUBTYPE}"
      AU_TYPE "${FAUST_AU_TYPE}"
      MAX_PARAMETERS ${FAUST_MAX_PARAMETERS}
      VERSION "${FAUST_VERSION}"
      VENDOR "${FAUST_VENDOR}"
      CLAP_DESCRIPTION "${FAUST_CLAP_DESCRIPTION}"
      CLAP_FEATURES ${FAUST_CLAP_FEATURES}
      VST3_CATEGORY "${FAUST_VST3_CATEGORY}"
      APP_NAME "${FAUST_APP_NAME}"
      LIBRARY_PATHS ${FAUST_LIBRARY_PATHS}
      INPUT_CHANNELS ${FAUST_INPUT_CHANNELS}
      OUTPUT_CHANNELS ${FAUST_OUTPUT_CHANNELS}
    )
  endif()
endfunction()

# Internal: Development mode - interpreter with hot-reload
function(_mplug_faust_development_mode target_name)
  cmake_parse_arguments(DEV
    ""
    "DSP_FILE;PLUGIN_ID;AU_SUBTYPE;AUV3_SUBTYPE;AU_TYPE;MAX_PARAMETERS;VERSION;VENDOR;CLAP_DESCRIPTION;VST3_CATEGORY;APP_NAME;INPUT_CHANNELS;OUTPUT_CHANNELS"
    "CLAP_FEATURES;LIBRARY_PATHS"
    ${ARGN}
  )

  # Ensure mplug_faust library exists
  _mplug_create_faust_library()

  if(NOT TARGET mplug_faust)
    message(FATAL_ERROR "mplug_add_faust_plugin: Development mode requires libfaust. Install Faust or use MODE PRODUCTION.")
  endif()

  # Generate wrapper header
  set(WRAPPER_HEADER "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_faust.h")

  # Build library paths string for C++
  set(LIBRARY_PATHS_CPP "")
  foreach(lib_path ${DEV_LIBRARY_PATHS})
    string(APPEND LIBRARY_PATHS_CPP "\"${lib_path}\", ")
  endforeach()

  # Determine if this is an instrument (needs MIDI, no audio input)
  set(IS_INSTRUMENT FALSE)
  if(DEV_AU_TYPE STREQUAL "aumu")
    set(IS_INSTRUMENT TRUE)
  endif()

  # Generate the instrument-specific members
  if(IS_INSTRUMENT)
    set(INSTRUMENT_MEMBERS "\
  static constexpr bool processesMidi() { return true; }
  static constexpr std::size_t inputBusCount() { return 0; }
  static constexpr std::size_t outputBusCount() { return 1; }
  static constexpr mplug::BusInfo inputBusInfo(std::size_t) { return {}; }
  static constexpr mplug::BusInfo outputBusInfo(std::size_t) { return {\"Output\", ${DEV_OUTPUT_CHANNELS}}; }
")
  else()
    set(INSTRUMENT_MEMBERS "")
  endif()

  file(WRITE "${WRAPPER_HEADER}" "\
#pragma once

#include <mplug/mplug_faust.h>
#include <mplug/mplug_plugin.h>
#include \"mplug_faust_plugin_impl.h\"

class ${target_name} : public mplug::faust::FaustPlugin<${DEV_MAX_PARAMETERS}, ${DEV_INPUT_CHANNELS}, ${DEV_OUTPUT_CHANNELS}>
{
public:
  ${target_name}()
  {
    loadDSP(\"${DEV_DSP_FILE}\", {${LIBRARY_PATHS_CPP}});
  }

  static constexpr std::string_view name() { return \"${DEV_APP_NAME}\"; }
${INSTRUMENT_MEMBERS}};

static_assert(mplug::Plugin<${target_name}>, \"${target_name} must satisfy the Plugin concept\");
")

  # Create plugin targets using standard mplug_add_plugin
  mplug_add_plugin(${target_name}
    PLUGIN_CLASS ${target_name}
    PLUGIN_HEADER ${WRAPPER_HEADER}
    PLUGIN_ID "${DEV_PLUGIN_ID}"
    AU_SUBTYPE "${DEV_AU_SUBTYPE}"
    AUV3_SUBTYPE "${DEV_AUV3_SUBTYPE}"
    AU_TYPE "${DEV_AU_TYPE}"
    VERSION "${DEV_VERSION}"
    VENDOR "${DEV_VENDOR}"
    CLAP_DESCRIPTION "${DEV_CLAP_DESCRIPTION}"
    CLAP_FEATURES ${DEV_CLAP_FEATURES}
    VST3_CATEGORY "${DEV_VST3_CATEGORY}"
    APP_NAME "${DEV_APP_NAME}"
    SOURCES
      ${WRAPPER_HEADER}
    LINK_LIBRARIES
      mplug_faust
  )

  # Add Faust include directories to all targets
  foreach(suffix AUv2 Clap VST3 App Cli Python)
    if(TARGET ${target_name}${suffix})
      target_include_directories(${target_name}${suffix}
        PRIVATE
          ${MPLUG_SOURCE_DIR}/src/faust
          ${FAUST_INCLUDE_DIR}
      )
    endif()
  endforeach()

  # Python target needs explicit linking to mplug_faust (not inherited from mplug_add_plugin)
  if(TARGET ${target_name}Python)
    target_link_libraries(${target_name}Python PRIVATE mplug_faust)
    if(APPLE)
      target_link_libraries(${target_name}Python PRIVATE
        "-framework CoreFoundation"
        "-framework CoreServices"
        "-framework Foundation"
      )
    endif()
  endif()
endfunction()

# Internal: Production mode - compile DSP to C++ at build time
function(_mplug_faust_production_mode target_name)
  cmake_parse_arguments(PROD
    ""
    "DSP_FILE;PLUGIN_ID;AU_SUBTYPE;AUV3_SUBTYPE;AU_TYPE;VERSION;VENDOR;CLAP_DESCRIPTION;VST3_CATEGORY;APP_NAME;INPUT_CHANNELS;OUTPUT_CHANNELS;MAX_PARAMETERS"
    "CLAP_FEATURES;LIBRARY_PATHS"
    ${ARGN}
  )

  if(NOT FAUST_EXECUTABLE)
    message(FATAL_ERROR "mplug_add_faust_plugin: Production mode requires Faust compiler. Install Faust or use MODE DEVELOPMENT.")
  endif()

  # Output paths for generated files
  set(GENERATED_CPP "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_faust_generated.cpp")
  set(GENERATED_HEADER "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_faust.h")

  # Build library path arguments for Faust compiler
  set(LIB_ARGS "")
  foreach(lib_path ${PROD_LIBRARY_PATHS})
    list(APPEND LIB_ARGS "-I" "${lib_path}")
  endforeach()

  # Architecture file path
  set(ARCH_FILE "${MPLUG_SOURCE_DIR}/cmake/templates/mplug_faust_arch.cpp")

  # Custom command to compile DSP to C++
  # Note: We don't use -cn to let Faust generate class "mydsp" - the architecture
  # file wraps it in FAUST_CLASS_NAME which we define via compile definition
  add_custom_command(
    OUTPUT ${GENERATED_CPP} ${GENERATED_HEADER}
    COMMAND ${FAUST_EXECUTABLE}
      -a "${ARCH_FILE}"
      -o "${GENERATED_CPP}"
      ${LIB_ARGS}
      "${PROD_DSP_FILE}"
    COMMAND ${CMAKE_COMMAND} -E echo "// Generated header for ${target_name}" > "${GENERATED_HEADER}"
    COMMAND ${CMAKE_COMMAND} -E cat "${GENERATED_CPP}" >> "${GENERATED_HEADER}"
    DEPENDS "${PROD_DSP_FILE}" "${ARCH_FILE}"
    COMMENT "Compiling Faust DSP: ${PROD_DSP_FILE}"
    VERBATIM
  )

  # Create plugin targets
  mplug_add_plugin(${target_name}
    PLUGIN_CLASS ${target_name}
    PLUGIN_HEADER ${GENERATED_HEADER}
    PLUGIN_ID "${PROD_PLUGIN_ID}"
    AU_SUBTYPE "${PROD_AU_SUBTYPE}"
    AUV3_SUBTYPE "${PROD_AUV3_SUBTYPE}"
    AU_TYPE "${PROD_AU_TYPE}"
    VERSION "${PROD_VERSION}"
    VENDOR "${PROD_VENDOR}"
    CLAP_DESCRIPTION "${PROD_CLAP_DESCRIPTION}"
    CLAP_FEATURES ${PROD_CLAP_FEATURES}
    VST3_CATEGORY "${PROD_VST3_CATEGORY}"
    APP_NAME "${PROD_APP_NAME}"
    SOURCES
      ${GENERATED_CPP}
      ${GENERATED_HEADER}
  )

  # Mark generated files as GENERATED
  set_source_files_properties(
    ${GENERATED_CPP}
    ${GENERATED_HEADER}
    PROPERTIES GENERATED TRUE
  )

  # Set default max parameters if not specified
  if(NOT PROD_MAX_PARAMETERS)
    set(PROD_MAX_PARAMETERS 64)
  endif()

  # Add compile definitions and Faust include directory for compiled mode
  foreach(suffix AUv2 Clap VST3 App Cli Python)
    if(TARGET ${target_name}${suffix})
      target_compile_definitions(${target_name}${suffix}
        PRIVATE
          MPLUG_FAUST_COMPILED=1
          FAUST_CLASS_NAME=${target_name}
          FAUST_MAX_PARAMETERS=${PROD_MAX_PARAMETERS}
      )
      target_include_directories(${target_name}${suffix}
        PRIVATE
          ${FAUST_INCLUDE_DIR}
      )
    endif()
  endforeach()
endfunction()

# mplug_add_faust_wclap - Creates a WCLAP target from a Faust DSP file
#
# This function compiles Faust DSP to C++ and then builds it as a WCLAP
# (WebAssembly CLAP) plugin. Requires Emscripten toolchain.
#
# Usage:
#   mplug_add_faust_wclap(FaustSynthWClap
#     DSP_FILE src/faust_synth.dsp
#     PLUGIN_ID "com.mplug.faustsynth"
#     PLUGIN_NAME "Faust Synth"
#     DESCRIPTION "A Faust-based synthesizer"
#     FEATURES "instrument" "synthesizer"
#   )
#
function(mplug_add_faust_wclap target_name)
  cmake_parse_arguments(FWCLAP
    ""
    "DSP_FILE;PLUGIN_ID;PLUGIN_NAME;DESCRIPTION;VENDOR;VERSION;MAX_PARAMETERS"
    "FEATURES;LIBRARY_PATHS"
    ${ARGN}
  )

  # Validate required arguments
  if(NOT FWCLAP_DSP_FILE)
    message(FATAL_ERROR "mplug_add_faust_wclap: DSP_FILE is required")
  endif()

  if(NOT FWCLAP_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_faust_wclap: PLUGIN_ID is required")
  endif()

  # Set defaults
  if(NOT FWCLAP_PLUGIN_NAME)
    set(FWCLAP_PLUGIN_NAME "${target_name}")
  endif()

  if(NOT FWCLAP_VENDOR)
    set(FWCLAP_VENDOR "MPlug")
  endif()

  if(NOT FWCLAP_VERSION)
    set(FWCLAP_VERSION "1.0.0")
  endif()

  if(NOT FWCLAP_MAX_PARAMETERS)
    set(FWCLAP_MAX_PARAMETERS 64)
  endif()

  if(NOT FWCLAP_FEATURES)
    set(FWCLAP_FEATURES "audio-effect")
  endif()

  # Add default Faust library path
  if(FAUST_LIBRARY_PATH)
    list(APPEND FWCLAP_LIBRARY_PATHS "${FAUST_LIBRARY_PATH}")
  endif()

  # Resolve DSP file path
  if(NOT IS_ABSOLUTE "${FWCLAP_DSP_FILE}")
    set(FWCLAP_DSP_FILE "${CMAKE_CURRENT_SOURCE_DIR}/${FWCLAP_DSP_FILE}")
  endif()

  # Check DSP file exists
  if(NOT EXISTS "${FWCLAP_DSP_FILE}")
    message(FATAL_ERROR "mplug_add_faust_wclap: DSP_FILE not found: ${FWCLAP_DSP_FILE}")
  endif()

  # Require Faust compiler
  if(NOT FAUST_EXECUTABLE)
    message(FATAL_ERROR "mplug_add_faust_wclap: Faust compiler not found. Install Faust.")
  endif()

  # Output paths for generated files
  set(GENERATED_CPP "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_faust_generated.cpp")
  set(GENERATED_HEADER "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_faust.h")

  # Build library path arguments for Faust compiler
  set(LIB_ARGS "")
  foreach(lib_path ${FWCLAP_LIBRARY_PATHS})
    list(APPEND LIB_ARGS "-I" "${lib_path}")
  endforeach()

  # Architecture file path
  set(ARCH_FILE "${MPLUG_SOURCE_DIR}/cmake/templates/mplug_faust_arch.cpp")

  # Custom command to compile DSP to C++
  add_custom_command(
    OUTPUT ${GENERATED_CPP} ${GENERATED_HEADER}
    COMMAND ${FAUST_EXECUTABLE}
      -a "${ARCH_FILE}"
      -o "${GENERATED_CPP}"
      ${LIB_ARGS}
      "${FWCLAP_DSP_FILE}"
    COMMAND ${CMAKE_COMMAND} -E echo "// Generated header for ${target_name}" > "${GENERATED_HEADER}"
    COMMAND ${CMAKE_COMMAND} -E cat "${GENERATED_CPP}" >> "${GENERATED_HEADER}"
    DEPENDS "${FWCLAP_DSP_FILE}" "${ARCH_FILE}"
    COMMENT "Compiling Faust DSP to C++ for WCLAP: ${FWCLAP_DSP_FILE}"
    VERBATIM
  )

  # Mark generated files as GENERATED
  set_source_files_properties(
    ${GENERATED_CPP}
    ${GENERATED_HEADER}
    PROPERTIES GENERATED TRUE
  )

  # Include WCLAP module and create target
  include(MPlugWClap)

  # Extract target base name without WClap suffix for the class name
  string(REGEX REPLACE "WClap$" "" FAUST_CLASS_NAME "${target_name}")

  mplug_add_wclap(${target_name}
    PLUGIN_CLASS "${FAUST_CLASS_NAME}"
    PLUGIN_HEADER "${GENERATED_HEADER}"
    PLUGIN_ID "${FWCLAP_PLUGIN_ID}"
    VENDOR "${FWCLAP_VENDOR}"
    VERSION "${FWCLAP_VERSION}"
    DESCRIPTION "${FWCLAP_DESCRIPTION}"
    FEATURES ${FWCLAP_FEATURES}
    SOURCES
      ${GENERATED_CPP}
      ${GENERATED_HEADER}
  )

  # Add Faust compile definitions
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_FAUST_COMPILED=1
      FAUST_CLASS_NAME=${FAUST_CLASS_NAME}
      FAUST_MAX_PARAMETERS=${FWCLAP_MAX_PARAMETERS}
  )

  # Add Faust include directory if available
  if(FAUST_INCLUDE_DIR)
    target_include_directories(${target_name}
      PRIVATE
        ${FAUST_INCLUDE_DIR}
    )
  endif()
endfunction()
