# MPlugAUv3.cmake
# CMake module for creating AudioUnit v3 app extensions and host apps
#
# Creates three targets per plugin:
#   - Framework: Contains the plugin DSP code
#   - Extension: App extension (.appex) referencing the framework
#   - App: SwiftUI host app embedding both
#
# Multi-platform support: macOS, iOS, iOS Simulator, visionOS, visionOS Simulator
#
# Usage:
#   mplug_add_auv3(MPlugGainAUv3
#     PLUGIN_CLASS MPlugGain
#     PLUGIN_HEADER src/mplug_gain.h
#     IDENTIFIER "com.mplug.gain"
#     SUBTYPE "gain"
#     MANUFACTURER "MPlg"
#     TYPE "aufx"
#     VERSION "1.0.0"
#     DESCRIPTION "A simple gain plugin"
#     TEAM_ID "YOUR_TEAM_ID"  # Optional, for device builds
#     SOURCES src/mplug_gain.cpp
#   )
#
# Parameters:
#   PLUGIN_CLASS  - C++ plugin class name (required)
#   PLUGIN_HEADER - Path to plugin header file (required)
#   IDENTIFIER    - Bundle identifier base, e.g., "com.mplug.gain" (required)
#   SUBTYPE       - 4-character AU subtype code (required)
#   MANUFACTURER  - 4-character manufacturer code (default: "MPlg")
#   TYPE          - AU type: aufx, aumu, aumf, augn (default: "aufx")
#   VERSION       - Version string (default: "1.0.0")
#   DESCRIPTION   - Plugin description
#   TEAM_ID       - Apple Developer Team ID for code signing
#   SOURCES       - Additional source files
#
# See also: docs/audiounit-v3.md

# AUv3 requires Apple platform and Xcode generator
if(NOT APPLE)
  function(mplug_add_auv3 target_name)
    message(STATUS "Skipping AUv3 ${target_name} (not building on Apple platform)")
  endfunction()
  return()
endif()

if(NOT CMAKE_GENERATOR MATCHES "Xcode")
  function(mplug_add_auv3 target_name)
    message(STATUS "Skipping AUv3 ${target_name} (requires Xcode generator, use -G Xcode)")
  endfunction()
  return()
endif()

# Enable Swift language for host app
enable_language(Swift)


# Main function to add an AUv3 plugin
# Creates three targets:
#   ${target_name}Framework - The framework containing the plugin code
#   ${target_name}Extension - The app extension (.appex)
#   ${target_name}App - SwiftUI host app embedding the extension
function(mplug_add_auv3 target_name)
  cmake_parse_arguments(AUV3
    ""
    "PLUGIN_CLASS;DISPLAY_NAME;PLUGIN_HEADER;IDENTIFIER;MANUFACTURER;VENDOR;SUBTYPE;TYPE;VERSION;DESCRIPTION;TEAM_ID"
    "SOURCES"
    ${ARGN}
  )

  if(NOT AUV3_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_auv3: PLUGIN_CLASS is required")
  endif()

  # Host-facing name (falls back to the class name).
  if(NOT AUV3_DISPLAY_NAME)
    set(AUV3_DISPLAY_NAME "${AUV3_PLUGIN_CLASS}")
  endif()

  if(NOT AUV3_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_auv3: PLUGIN_HEADER is required")
  endif()

  if(NOT AUV3_IDENTIFIER)
    message(FATAL_ERROR "mplug_add_auv3: IDENTIFIER is required (e.g., com.mplug.gain)")
  endif()

  if(NOT AUV3_MANUFACTURER)
    set(AUV3_MANUFACTURER "MPlg")
  endif()

  # Human-readable vendor for the host-facing "Vendor: Name" string; the
  # 4-char MANUFACTURER code stays the component's manufacturer OSType.
  if(NOT AUV3_VENDOR)
    set(AUV3_VENDOR "${AUV3_MANUFACTURER}")
  endif()

  if(NOT AUV3_SUBTYPE)
    message(FATAL_ERROR "mplug_add_auv3: SUBTYPE is required (4-char code)")
  endif()

  if(NOT AUV3_TYPE)
    set(AUV3_TYPE "aufx")  # Effect by default
  endif()

  if(NOT AUV3_VERSION)
    set(AUV3_VERSION "1.0.0")
  endif()

  if(NOT AUV3_DESCRIPTION)
    set(AUV3_DESCRIPTION "${AUV3_PLUGIN_CLASS}")
  endif()

  # Parse version
  string(REPLACE "." ";" VERSION_LIST ${AUV3_VERSION})
  list(GET VERSION_LIST 0 VERSION_MAJOR)
  list(GET VERSION_LIST 1 VERSION_MINOR)
  list(GET VERSION_LIST 2 VERSION_PATCH)
  math(EXPR AUV3_VERSION_HEX "(${VERSION_MAJOR} << 16) | (${VERSION_MINOR} << 8) | ${VERSION_PATCH}")

  # Determine AU tag based on type
  if(AUV3_TYPE STREQUAL "aumu")
    set(AUV3_TAG "Instrument")
  elseif(AUV3_TYPE STREQUAL "aumf")
    set(AUV3_TAG "MIDI Processor")
  elseif(AUV3_TYPE STREQUAL "augn")
    set(AUV3_TAG "Generator")
  else()
    set(AUV3_TAG "Effect")
  endif()

  # Set up identifiers
  # Note: Extension ID must be prefixed with app ID for embedded extensions
  set(FRAMEWORK_NAME "${AUV3_PLUGIN_CLASS}AU")
  set(EXTENSION_NAME "${AUV3_PLUGIN_CLASS}AUv3")
  set(APP_IDENTIFIER "${AUV3_IDENTIFIER}.app")
  set(FRAMEWORK_IDENTIFIER "${AUV3_IDENTIFIER}.framework")
  set(EXTENSION_IDENTIFIER "${APP_IDENTIFIER}.auv3")

  # Class names for Objective-C
  set(AU_CLASS_NAME "${AUV3_PLUGIN_CLASS}AUAudioUnit")
  set(VC_CLASS_NAME "${AUV3_PLUGIN_CLASS}AUViewController")

  # Configure template variables for plists
  set(MPLUG_AUV3_PLUGIN_CLASS ${AUV3_PLUGIN_CLASS})
  set(MPLUG_AUV3_DISPLAY_NAME "${AUV3_DISPLAY_NAME}")
  set(MPLUG_AUV3_FRAMEWORK_NAME ${FRAMEWORK_NAME})
  set(MPLUG_AUV3_EXTENSION_NAME ${EXTENSION_NAME})
  set(MPLUG_AUV3_FRAMEWORK_IDENTIFIER ${FRAMEWORK_IDENTIFIER})
  set(MPLUG_AUV3_EXTENSION_IDENTIFIER ${EXTENSION_IDENTIFIER})
  set(MPLUG_AUV3_VERSION ${AUV3_VERSION})
  set(MPLUG_AUV3_VERSION_HEX ${AUV3_VERSION_HEX})
  set(MPLUG_AUV3_MANUFACTURER ${AUV3_MANUFACTURER})
  set(MPLUG_AUV3_VENDOR "${AUV3_VENDOR}")
  set(MPLUG_AUV3_SUBTYPE ${AUV3_SUBTYPE})
  set(MPLUG_AUV3_TYPE ${AUV3_TYPE})
  set(MPLUG_AUV3_TAG ${AUV3_TAG})
  set(MPLUG_AUV3_DESCRIPTION ${AUV3_DESCRIPTION})
  set(MPLUG_AUV3_AU_CLASS ${AU_CLASS_NAME})
  set(MPLUG_AUV3_VC_CLASS ${VC_CLASS_NAME})

  # Configure Info.plist files
  set(FRAMEWORK_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/AUv3-Framework-Info.plist.in")
  set(FRAMEWORK_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}Framework-Info.plist")
  configure_file("${FRAMEWORK_PLIST_IN}" "${FRAMEWORK_PLIST_OUT}" @ONLY)

  set(EXTENSION_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/AUv3-Extension-Info.plist.in")
  set(EXTENSION_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}Extension-Info.plist")
  configure_file("${EXTENSION_PLIST_IN}" "${EXTENSION_PLIST_OUT}" @ONLY)

  # Generate header declaring the generated AU classes (for Swift visibility)
  set(GENERATED_CLASSES_HEADER "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_AUClasses.h")
  file(WRITE "${GENERATED_CLASSES_HEADER}"
"// Auto-generated AUv3 class declarations for ${AUV3_PLUGIN_CLASS}
// This header is needed for Swift to see the Objective-C classes generated by MPLUG_AUV3 macro

#pragma once

#import \"MPlugAUAudioUnit.h\"
#import \"MPlugAUViewController.h\"

@interface ${AU_CLASS_NAME} : MPlugAUAudioUnitBase
@end

@interface ${VC_CLASS_NAME} : MPlugAUViewControllerBase <AUAudioUnitFactory>
@property (nonatomic, strong) AUAudioUnit* audioUnit;
@end
")

  # Generate the framework umbrella header for Swift import
  set(UMBRELLA_HEADER "${CMAKE_CURRENT_BINARY_DIR}/${FRAMEWORK_NAME}.h")
  file(WRITE "${UMBRELLA_HEADER}"
"//
//  ${FRAMEWORK_NAME}.h
//  Umbrella header for ${AUV3_PLUGIN_CLASS} AUv3 Framework
//
//  Auto-generated by MPlug CMake
//

#import <Foundation/Foundation.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AVFAudio/AVFAudio.h>

//! Project version number for ${FRAMEWORK_NAME}.
FOUNDATION_EXPORT double ${FRAMEWORK_NAME}VersionNumber;

//! Project version string for ${FRAMEWORK_NAME}.
FOUNDATION_EXPORT const unsigned char ${FRAMEWORK_NAME}VersionString[];

// Import base classes
#import \"MPlugAUAudioUnit.h\"
#import \"MPlugAUViewController.h\"

// Import generated plugin-specific classes
#import \"${target_name}_AUClasses.h\"
")

  # Generate the framework entry point (contains the plugin code)
  set(FRAMEWORK_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_auv3_entry.mm")
  file(WRITE "${FRAMEWORK_ENTRY_FILE}"
"// Auto-generated AUv3 entry point for ${AUV3_PLUGIN_CLASS}
#include \"${AUV3_PLUGIN_HEADER}\"
#include \"mplug_auv3_factory.h\"

MPLUG_AUV3(${AUV3_PLUGIN_CLASS}, ${AU_CLASS_NAME}, ${VC_CLASS_NAME})
")

  # Create the Framework target
  set(FRAMEWORK_TARGET "${target_name}Framework")
  add_library(${FRAMEWORK_TARGET} SHARED
    ${AUV3_SOURCES}
    ${FRAMEWORK_ENTRY_FILE}
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUAudioUnit.mm"
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUViewController.mm"
    ${UMBRELLA_HEADER}
  )

  set_target_properties(${FRAMEWORK_TARGET} PROPERTIES
    FRAMEWORK TRUE
    FRAMEWORK_VERSION "A"
    OUTPUT_NAME "${FRAMEWORK_NAME}"
    MACOSX_FRAMEWORK_IDENTIFIER "${FRAMEWORK_IDENTIFIER}"
    MACOSX_FRAMEWORK_INFO_PLIST "${FRAMEWORK_PLIST_OUT}"
    PUBLIC_HEADER "${UMBRELLA_HEADER};${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUAudioUnit.h;${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUViewController.h"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${FRAMEWORK_IDENTIFIER}"
    XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC "YES"
    XCODE_ATTRIBUTE_DEFINES_MODULE "YES"
    XCODE_ATTRIBUTE_MODULEMAP_FILE ""
    XCODE_ATTRIBUTE_INSTALL_PATH "@rpath"
    XCODE_ATTRIBUTE_SKIP_INSTALL "YES"

    # Multi-platform support
    XCODE_ATTRIBUTE_SUPPORTED_PLATFORMS "macosx iphoneos iphonesimulator xros xrsimulator"
    XCODE_ATTRIBUTE_MACOSX_DEPLOYMENT_TARGET "15.0"
    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "18.0"
    XCODE_ATTRIBUTE_XROS_DEPLOYMENT_TARGET "2.0"

    # Use per-platform output directories (e.g., out/Debug-iphoneos, out/Debug-macosx)
    XCODE_ATTRIBUTE_CONFIGURATION_BUILD_DIR "${CMAKE_BINARY_DIR}/out/$(CONFIGURATION)$(EFFECTIVE_PLATFORM_NAME)"

    # Don't add SDK-specific framework search paths (use inherited from SDK)
    XCODE_ATTRIBUTE_FRAMEWORK_SEARCH_PATHS "$(inherited)"

    # Don't let CMake create the Link Binary build phase - we control it via OTHER_LDFLAGS
    # This prevents CMake from adding macOS-only frameworks (AppKit, Cocoa) for ObjC++
    XCODE_LINK_BUILD_PHASE_MODE NONE
  )

  # Code signing - required for device builds
  if(AUV3_TEAM_ID)
    set_target_properties(${FRAMEWORK_TARGET} PROPERTIES
      XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
      XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${AUV3_TEAM_ID}"
    )
  endif()

  # Use SDK-conditional linker flags to handle different frameworks per platform
  # macOS gets AppKit/Cocoa, iOS/visionOS only get cross-platform frameworks
  set(COMMON_FRAMEWORKS "-framework AudioToolbox -framework AVFAudio -framework CoreAudioKit -framework CoreFoundation -framework Foundation -lobjc")
  set_target_properties(${FRAMEWORK_TARGET} PROPERTIES
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=macosx*]" "${COMMON_FRAMEWORKS} -framework AppKit -framework Cocoa"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphoneos*]" "${COMMON_FRAMEWORKS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphonesimulator*]" "${COMMON_FRAMEWORKS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xros*]" "${COMMON_FRAMEWORKS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xrsimulator*]" "${COMMON_FRAMEWORKS}"
  )

  # Include directories - use choc include path directly (header-only library)
  target_include_directories(${FRAMEWORK_TARGET}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/auv3
      ${MPLUG_SOURCE_DIR}/modules/choc
  )

  target_compile_definitions(${FRAMEWORK_TARGET}
    PRIVATE
      MPLUG_BUILDING_AUV3=1
  )

  # Add public headers as sources with MACOSX_PACKAGE_LOCATION to copy them to Headers/
  # This is the correct way to add headers to frameworks with Xcode generator
  set_source_files_properties(
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUAudioUnit.h"
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUViewController.h"
    "${GENERATED_CLASSES_HEADER}"
    PROPERTIES
    MACOSX_PACKAGE_LOCATION Headers
  )
  target_sources(${FRAMEWORK_TARGET} PRIVATE
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUAudioUnit.h"
    "${MPLUG_SOURCE_DIR}/src/formats/auv3/MPlugAUViewController.h"
    "${GENERATED_CLASSES_HEADER}"
  )

  # Create the App Extension target
  set(EXTENSION_TARGET "${target_name}Extension")

  # Generate a minimal extension entry point
  set(EXTENSION_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_appex_entry.mm")
  file(WRITE "${EXTENSION_ENTRY_FILE}"
"// Auto-generated AUv3 app extension entry for ${AUV3_PLUGIN_CLASS}
// This file is intentionally minimal - all code is in the framework
#import <Foundation/Foundation.h>
")

  # For Xcode, we use add_library with MODULE type and set XCODE_PRODUCT_TYPE
  add_library(${EXTENSION_TARGET} MODULE
    ${EXTENSION_ENTRY_FILE}
  )

  set_target_properties(${EXTENSION_TARGET} PROPERTIES
    BUNDLE TRUE
    BUNDLE_EXTENSION "appex"
    OUTPUT_NAME "${EXTENSION_NAME}"
    MACOSX_BUNDLE_INFO_PLIST "${EXTENSION_PLIST_OUT}"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${EXTENSION_IDENTIFIER}"
    XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC "YES"
    XCODE_ATTRIBUTE_SKIP_INSTALL "YES"
    XCODE_PRODUCT_TYPE "com.apple.product-type.app-extension"
    XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/../Frameworks @executable_path/Frameworks"
    XCODE_EMBED_FRAMEWORKS "${FRAMEWORK_TARGET}"
    XCODE_EMBED_FRAMEWORKS_CODE_SIGN_ON_COPY "YES"
    XCODE_EMBED_FRAMEWORKS_REMOVE_HEADERS_ON_COPY "YES"

    # Multi-platform support
    XCODE_ATTRIBUTE_SUPPORTED_PLATFORMS "macosx iphoneos iphonesimulator xros xrsimulator"
    XCODE_ATTRIBUTE_MACOSX_DEPLOYMENT_TARGET "15.0"
    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "18.0"
    XCODE_ATTRIBUTE_XROS_DEPLOYMENT_TARGET "2.0"

    # Use per-platform output directories
    XCODE_ATTRIBUTE_CONFIGURATION_BUILD_DIR "${CMAKE_BINARY_DIR}/out/$(CONFIGURATION)$(EFFECTIVE_PLATFORM_NAME)"
    XCODE_ATTRIBUTE_FRAMEWORK_SEARCH_PATHS "$(inherited)"

    # Don't let CMake create the Link Binary build phase - we control it via OTHER_LDFLAGS
    XCODE_LINK_BUILD_PHASE_MODE NONE
  )

  # Code signing for extension - required for device builds
  if(AUV3_TEAM_ID)
    set_target_properties(${EXTENSION_TARGET} PROPERTIES
      XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
      XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${AUV3_TEAM_ID}"
    )
  endif()

  # Use SDK-conditional linker flags (extension only needs Foundation and the framework)
  set(EXTENSION_COMMON_LDFLAGS "-framework Foundation -lobjc")
  set_target_properties(${EXTENSION_TARGET} PROPERTIES
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=macosx*]" "${EXTENSION_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphoneos*]" "${EXTENSION_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphonesimulator*]" "${EXTENSION_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xros*]" "${EXTENSION_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xrsimulator*]" "${EXTENSION_COMMON_LDFLAGS}"
  )

  # Link the framework target (this creates the dependency)
  target_link_libraries(${EXTENSION_TARGET}
    PRIVATE
      ${FRAMEWORK_TARGET}
  )

  # Ensure the framework is built before the extension
  add_dependencies(${EXTENSION_TARGET} ${FRAMEWORK_TARGET})

  # ============================================================================
  # Host App Target (SwiftUI)
  # ============================================================================
  set(APP_TARGET "${target_name}App")
  set(APP_NAME "${AUV3_PLUGIN_CLASS} AUv3")

  # Generate the configured Swift entry point
  set(APP_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_AUv3HostApp.swift")
  configure_file(
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/AUv3HostApp.swift.in"
    "${APP_ENTRY_FILE}"
    @ONLY
  )

  # Generate the configured SimplePlayEngine with AU class registration
  set(APP_PLAY_ENGINE_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_SimplePlayEngine.swift")
  configure_file(
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Common/Audio/SimplePlayEngine.swift.in"
    "${APP_PLAY_ENGINE_FILE}"
    @ONLY
  )

  # Collect Swift source files from template (excluding .in templates and static SimplePlayEngine)
  file(GLOB APP_SWIFT_SOURCES
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/*.swift"
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Model/*.swift"
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Common/*.swift"
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Common/MIDI/*.swift"
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Common/String/*.swift"
    "${MPLUG_SOURCE_DIR}/templates/auv3-host/AUv3Host/Common/UI/*.swift"
  )
  # Note: Common/Audio/*.swift is excluded - we use the generated SimplePlayEngine instead

  # Create the host app executable
  add_executable(${APP_TARGET}
    ${APP_ENTRY_FILE}
    ${APP_PLAY_ENGINE_FILE}
    ${APP_SWIFT_SOURCES}
  )

  set_target_properties(${APP_TARGET} PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER "${APP_IDENTIFIER}"
    MACOSX_BUNDLE_BUNDLE_NAME "${APP_NAME}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${AUV3_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${AUV3_VERSION}"
    OUTPUT_NAME "${APP_NAME}"

    # Swift settings
    XCODE_ATTRIBUTE_SWIFT_VERSION "6.0"
    XCODE_ATTRIBUTE_CLANG_ENABLE_MODULES "YES"

    # Multi-platform support
    XCODE_ATTRIBUTE_SUPPORTED_PLATFORMS "macosx iphoneos iphonesimulator xros xrsimulator"
    XCODE_ATTRIBUTE_MACOSX_DEPLOYMENT_TARGET "15.0"
    XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "18.0"
    XCODE_ATTRIBUTE_XROS_DEPLOYMENT_TARGET "2.0"

    # Code signing - leave empty to allow Xcode to manage based on context
    # Will be configured below if TEAM_ID is provided

    # Runtime paths for finding embedded frameworks (works for all platforms)
    XCODE_ATTRIBUTE_LD_RUNPATH_SEARCH_PATHS "@executable_path/../Frameworks @executable_path/Frameworks"

    # Use per-platform output directories
    XCODE_ATTRIBUTE_CONFIGURATION_BUILD_DIR "${CMAKE_BINARY_DIR}/out/$(CONFIGURATION)$(EFFECTIVE_PLATFORM_NAME)"
    XCODE_ATTRIBUTE_FRAMEWORK_SEARCH_PATHS "$(inherited)"

    # Don't let CMake create the Link Binary build phase - we control it via OTHER_LDFLAGS
    XCODE_LINK_BUILD_PHASE_MODE NONE
  )

  # Code signing for app - required for device builds
  if(AUV3_TEAM_ID)
    set_target_properties(${APP_TARGET} PROPERTIES
      XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
      XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "${AUV3_TEAM_ID}"
    )
  endif()

  # Use SDK-conditional linker flags (app needs audio frameworks for playback)
  set(APP_COMMON_LDFLAGS "-framework AVFAudio -framework CoreAudioKit -framework CoreMIDI -framework AudioToolbox -lobjc")
  set_target_properties(${APP_TARGET} PROPERTIES
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=macosx*]" "${APP_COMMON_LDFLAGS} -framework AppKit -framework Cocoa"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphoneos*]" "${APP_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=iphonesimulator*]" "${APP_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xros*]" "${APP_COMMON_LDFLAGS}"
    "XCODE_ATTRIBUTE_OTHER_LDFLAGS[sdk=xrsimulator*]" "${APP_COMMON_LDFLAGS}"
  )

  # Link the framework target (this creates the dependency)
  target_link_libraries(${APP_TARGET} PRIVATE
    ${FRAMEWORK_TARGET}
  )

  # Use Xcode's embed phases for cross-platform compatibility
  set_target_properties(${APP_TARGET} PROPERTIES
    # Embed the framework (Xcode handles platform-specific paths)
    XCODE_EMBED_FRAMEWORKS "${FRAMEWORK_TARGET}"
    XCODE_EMBED_FRAMEWORKS_CODE_SIGN_ON_COPY "YES"
    XCODE_EMBED_FRAMEWORKS_REMOVE_HEADERS_ON_COPY "YES"

    # Embed the extension
    XCODE_EMBED_APP_EXTENSIONS "${EXTENSION_TARGET}"
    XCODE_EMBED_APP_EXTENSIONS_CODE_SIGN_ON_COPY "YES"
  )

  # Ensure framework and extension are built before app
  add_dependencies(${APP_TARGET} ${EXTENSION_TARGET})

  message(STATUS "AUv3: Created ${FRAMEWORK_TARGET} (framework), ${EXTENSION_TARGET} (extension), ${APP_TARGET} (host app)")

endfunction()
