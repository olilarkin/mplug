# MPlugPlugin.cmake
# Unified macro for creating all plugin formats from a single definition

include(MPlugAAX)
include(MPlugApp)
include(MPlugAudioUnit)
include(MPlugAUv3)
include(MPlugClap)
include(MPlugCli)
include(MPlugMax)
include(MPlugPython)
include(MPlugVST2)
include(MPlugVST3)

# mplug_add_plugin - Creates all plugin formats from unified parameters
#
# Usage:
#   mplug_add_plugin(MPlugGain
#     PLUGIN_CLASS MPlugGain
#     PLUGIN_HEADER src/mplug_gain.h
#     PLUGIN_ID "com.mplug.gain"
#     AU_SUBTYPE "gain"
#     AU_TYPE "aufx"
#     CLAP_DESCRIPTION "A simple stereo gain plugin"
#     CLAP_FEATURES "audio-effect" "utility" "stereo"
#     VST3_CATEGORY "Fx"
#     APP_NAME "MPlug Gain"
#     SOURCES
#       src/mplug_gain.h
#       src/mplug_gain.cpp
#     EDITOR_SOURCES
#       src/mplug_gain_editor_mac.mm
#     LINK_LIBRARIES
#       ${COCOA_FRAMEWORK}
#   )
#
# Parameters:
#   NAME_PREFIX      - Base name for targets (e.g., "MPlugGain" -> MPlugGainClap, MPlugGainVST3, etc.)
#   PLUGIN_CLASS     - C++ class name (required)
#   DISPLAY_NAME     - Host-facing plugin name shown in DAW browsers for VST3/AU/CLAP/AUv3
#                      (default: PLUGIN_CLASS). May contain spaces/punctuation, unlike the class.
#   PLUGIN_HEADER    - Path to plugin header file (required)
#   PLUGIN_ID        - Reverse-domain identifier (required, e.g., "com.mplug.gain")
#   VERSION          - Plugin version (default: "1.0.0")
#   VENDOR           - Vendor name (default: "MPlug")
#   AU_SUBTYPE       - AudioUnit 4-char subtype code (required for AU)
#   AUV3_SUBTYPE     - AudioUnit v3 4-char subtype code (default: same as AU_SUBTYPE)
#                      Use a different value to test AUv2 and AUv3 independently on macOS
#   AU_TYPE          - AudioUnit type: "aufx" (effect), "aumu" (instrument), "aumi" (MIDI) (default: "aufx")
#   AU_FACTORY       - AudioUnit factory name (default: ${PLUGIN_CLASS}AUFactory)
#   AU_MANUFACTURER  - AudioUnit manufacturer code (default: "MPlg")
#   CLAP_DESCRIPTION - CLAP plugin description
#   CLAP_FEATURES    - List of CLAP features (default: "audio-effect")
#   VST3_CATEGORY    - VST3 category string (default: "Fx")
#   APP_NAME         - Standalone app display name (default: derived from PLUGIN_CLASS)
#   MAX_NAME         - Max/MSP object/external name (default: derived from PLUGIN_ID)
#   MAX_ENABLED      - Whether to generate the Max/MSP target for this plugin (default: ON)
#   PYTHON_MODULE    - Python module name (default: lowercase PLUGIN_CLASS)
#   SOURCES          - List of source files (required)
#   EDITOR_SOURCES   - Additional sources for GUI formats (AU, CLAP, VST3, App - not CLI/Python)
#   LINK_LIBRARIES   - Additional libraries to link to all targets
#
function(mplug_add_plugin name_prefix)
  cmake_parse_arguments(PLUG
    "MAX_ENABLED"
    "PLUGIN_CLASS;DISPLAY_NAME;PLUGIN_HEADER;PLUGIN_ID;VERSION;VENDOR;AU_SUBTYPE;AUV3_SUBTYPE;AU_TYPE;AU_FACTORY;AU_MANUFACTURER;CLAP_DESCRIPTION;VST3_CATEGORY;VST2_ID;AAX_CATEGORY;AAX_MANUFACTURER_ID;AAX_PRODUCT_ID;AAX_TYPE_ID;APP_NAME;MAX_NAME;PYTHON_MODULE;BUNDLE_NAME"
    "SOURCES;CLAP_FEATURES;EDITOR_SOURCES;LINK_LIBRARIES"
    ${ARGN}
  )

  # Validate required parameters
  if(NOT PLUG_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_plugin: PLUGIN_CLASS is required")
  endif()

  if(NOT PLUG_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_plugin: PLUGIN_HEADER is required")
  endif()

  if(NOT PLUG_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_plugin: PLUGIN_ID is required")
  endif()

  if(NOT PLUG_SOURCES)
    message(FATAL_ERROR "mplug_add_plugin: SOURCES is required")
  endif()

  if(NOT PLUG_AU_SUBTYPE)
    message(FATAL_ERROR "mplug_add_plugin: AU_SUBTYPE is required (4-char code)")
  endif()

  # Set defaults
  if(NOT PLUG_VERSION)
    set(PLUG_VERSION "1.0.0")
  endif()

  if(NOT PLUG_VENDOR)
    set(PLUG_VENDOR "MPlug")
  endif()

  if(NOT PLUG_AU_TYPE)
    set(PLUG_AU_TYPE "aufx")
  endif()

  if(NOT PLUG_AUV3_SUBTYPE)
    set(PLUG_AUV3_SUBTYPE "${PLUG_AU_SUBTYPE}")
  endif()

  if(NOT PLUG_AU_FACTORY)
    set(PLUG_AU_FACTORY "${PLUG_PLUGIN_CLASS}AUFactory")
  endif()

  if(NOT PLUG_AU_MANUFACTURER)
    set(PLUG_AU_MANUFACTURER "MPlg")
  endif()

  if(NOT PLUG_CLAP_FEATURES)
    set(PLUG_CLAP_FEATURES "audio-effect")
  endif()

  if(NOT PLUG_VST3_CATEGORY)
    set(PLUG_VST3_CATEGORY "Fx")
  endif()

  if(NOT PLUG_AAX_CATEGORY)
    set(PLUG_AAX_CATEGORY "AAX_ePlugInCategory_None")
  endif()

  if(NOT PLUG_AAX_MANUFACTURER_ID)
    set(PLUG_AAX_MANUFACTURER_ID "${PLUG_AU_MANUFACTURER}")
  endif()

  if(NOT PLUG_AAX_PRODUCT_ID)
    set(PLUG_AAX_PRODUCT_ID "none")
  endif()

  if(NOT PLUG_AAX_TYPE_ID)
    set(PLUG_AAX_TYPE_ID "none")
  endif()

  if(NOT PLUG_VST2_ID)
    set(PLUG_VST2_ID "${PLUG_AU_SUBTYPE}")
  endif()

  if(NOT PLUG_APP_NAME)
    # Derive app name from plugin class (insert spaces before capitals)
    string(REGEX REPLACE "([A-Z])" " \\1" PLUG_APP_NAME "${PLUG_PLUGIN_CLASS}")
    string(STRIP "${PLUG_APP_NAME}" PLUG_APP_NAME)
  endif()

  # Host-facing plugin name shown in DAW plugin browsers (VST3/AU/CLAP/AUv3).
  # Unlike PLUGIN_CLASS (a C++ identifier that also names the binary and bundle),
  # this is a free-form string and may contain spaces/punctuation. Defaults to
  # the class name so existing plugins are unchanged.
  if(NOT PLUG_DISPLAY_NAME)
    set(PLUG_DISPLAY_NAME "${PLUG_PLUGIN_CLASS}")
  endif()

  if(NOT PLUG_BUNDLE_NAME)
    set(PLUG_BUNDLE_NAME "${PLUG_PLUGIN_CLASS}")
  endif()

  if(NOT PLUG_PYTHON_MODULE)
    # Default Python module name to lowercase plugin class
    string(TOLOWER "${PLUG_PLUGIN_CLASS}" PLUG_PYTHON_MODULE)
  endif()

  if(NOT DEFINED PLUG_MAX_ENABLED)
    set(PLUG_MAX_ENABLED TRUE)
  endif()

  # Combine sources with editor sources for GUI formats
  set(GUI_SOURCES ${PLUG_SOURCES} ${PLUG_EDITOR_SOURCES})

  # AudioUnit v2
  mplug_add_audiounit(${name_prefix}AUv2
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    BUNDLE_NAME "${PLUG_BUNDLE_NAME}"
    DISPLAY_NAME "${PLUG_DISPLAY_NAME}"
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    FACTORY_NAME ${PLUG_AU_FACTORY}
    IDENTIFIER "${PLUG_PLUGIN_ID}"
    MANUFACTURER "${PLUG_AU_MANUFACTURER}"
    VENDOR "${PLUG_VENDOR}"
    SUBTYPE "${PLUG_AU_SUBTYPE}"
    TYPE "${PLUG_AU_TYPE}"
    VERSION "${PLUG_VERSION}"
    SOURCES ${GUI_SOURCES}
  )
  if(TARGET ${name_prefix}AUv2 AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}AUv2 PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # AudioUnit v3 (if enabled and using Xcode generator)
  # Note: Uses PLUG_SOURCES only (no editor) - AUv3 is headless for now
  if(MPLUG_BUILD_AUV3)
    # Build TEAM_ID argument if provided
    set(_AUV3_TEAM_ID_ARG)
    if(MPLUG_AUV3_TEAM_ID)
      set(_AUV3_TEAM_ID_ARG TEAM_ID "${MPLUG_AUV3_TEAM_ID}")
    endif()

    mplug_add_auv3(${name_prefix}AUv3
      PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
      DISPLAY_NAME "${PLUG_DISPLAY_NAME}"
      PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
      IDENTIFIER "${PLUG_PLUGIN_ID}"
      MANUFACTURER "${PLUG_AU_MANUFACTURER}"
      SUBTYPE "${PLUG_AUV3_SUBTYPE}"
      TYPE "${PLUG_AU_TYPE}"
      VERSION "${PLUG_VERSION}"
      DESCRIPTION "${PLUG_CLAP_DESCRIPTION}"
      SOURCES ${PLUG_SOURCES}
      ${_AUV3_TEAM_ID_ARG}
    )
    if(TARGET ${name_prefix}AUv3Framework AND PLUG_LINK_LIBRARIES)
      target_link_libraries(${name_prefix}AUv3Framework PRIVATE ${PLUG_LINK_LIBRARIES})
    endif()
  endif()

  # CLAP
  mplug_add_clap(${name_prefix}Clap
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    BUNDLE_NAME "${PLUG_BUNDLE_NAME}"
    DISPLAY_NAME "${PLUG_DISPLAY_NAME}"
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    PLUGIN_ID "${PLUG_PLUGIN_ID}"
    VENDOR "${PLUG_VENDOR}"
    VERSION "${PLUG_VERSION}"
    DESCRIPTION "${PLUG_CLAP_DESCRIPTION}"
    FEATURES ${PLUG_CLAP_FEATURES}
    SOURCES ${GUI_SOURCES}
  )
  if(PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}Clap PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # VST3
  mplug_add_vst3(${name_prefix}VST3
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    BUNDLE_NAME "${PLUG_BUNDLE_NAME}"
    DISPLAY_NAME "${PLUG_DISPLAY_NAME}"
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    PLUGIN_ID "${PLUG_PLUGIN_ID}"
    VENDOR "${PLUG_VENDOR}"
    VERSION "${PLUG_VERSION}"
    CATEGORY "${PLUG_VST3_CATEGORY}"
    SOURCES ${GUI_SOURCES}
  )
  if(PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}VST3 PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # VST2 (if SDK is available)
  mplug_add_vst2(${name_prefix}VST2
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    PLUGIN_ID "${PLUG_PLUGIN_ID}"
    VENDOR "${PLUG_VENDOR}"
    VERSION "${PLUG_VERSION}"
    UNIQUE_ID "${PLUG_VST2_ID}"
    SOURCES ${GUI_SOURCES}
  )
  if(TARGET ${name_prefix}VST2 AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}VST2 PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # AAX (if SDK is available)
  mplug_add_aax(${name_prefix}AAX
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    PLUGIN_ID "${PLUG_PLUGIN_ID}"
    VENDOR "${PLUG_VENDOR}"
    VERSION "${PLUG_VERSION}"
    CATEGORY "${PLUG_AAX_CATEGORY}"
    MANUFACTURER_ID "${PLUG_AAX_MANUFACTURER_ID}"
    PRODUCT_ID "${PLUG_AAX_PRODUCT_ID}"
    TYPE_ID "${PLUG_AAX_TYPE_ID}"
    SOURCES ${GUI_SOURCES}
  )
  if(TARGET ${name_prefix}AAX AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}AAX PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # Standalone App
  mplug_add_app(${name_prefix}App
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    APP_NAME "${PLUG_APP_NAME}"
    IDENTIFIER "${PLUG_PLUGIN_ID}.app"
    VERSION "${PLUG_VERSION}"
    SOURCES ${GUI_SOURCES}
  )
  if(TARGET ${name_prefix}App AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}App PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # CLI (headless - no editor sources)
  mplug_add_cli(${name_prefix}Cli
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    SOURCES ${PLUG_SOURCES}
  )
  if(TARGET ${name_prefix}Cli AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}Cli PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # Python module (headless - no editor sources)
  mplug_add_python(${name_prefix}Python
    PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
    PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
    MODULE_NAME ${PLUG_PYTHON_MODULE}
    SOURCES ${PLUG_SOURCES}
  )
  if(TARGET ${name_prefix}Python AND PLUG_LINK_LIBRARIES)
    target_link_libraries(${name_prefix}Python PRIVATE ${PLUG_LINK_LIBRARIES})
  endif()

  # Max/MSP external
  if(MPLUG_BUILD_MAX AND PLUG_MAX_ENABLED)
    mplug_add_max(${name_prefix}Max
      PLUGIN_CLASS ${PLUG_PLUGIN_CLASS}
      PLUGIN_HEADER ${PLUG_PLUGIN_HEADER}
      PLUGIN_ID "${PLUG_PLUGIN_ID}"
      OBJECT_NAME "${PLUG_MAX_NAME}"
      VERSION "${PLUG_VERSION}"
      SOURCES ${PLUG_SOURCES}
    )
    if(TARGET ${name_prefix}Max AND PLUG_LINK_LIBRARIES)
      target_link_libraries(${name_prefix}Max PRIVATE ${PLUG_LINK_LIBRARIES})
    endif()
  endif()

  # Standalone RTSan instrumentation
  if(MPLUG_ENABLE_RTSAN_STANDALONE)
    foreach(suffix AUv2 Clap VST2 VST3 AAX App Cli Max)
      if(TARGET ${name_prefix}${suffix})
        mplug_enable_rtsan_standalone(${name_prefix}${suffix})
      endif()
    endforeach()
    if(MPLUG_BUILD_AUV3 AND TARGET ${name_prefix}AUv3Framework)
      mplug_enable_rtsan_standalone(${name_prefix}AUv3Framework)
    endif()
  endif()

endfunction()
