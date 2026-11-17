# MPlugAudioUnit.cmake
# CMake module for creating AudioUnit v2 bundles

# AudioUnit v2 is macOS-only (iOS and visionOS use AudioUnit v3)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  function(mplug_add_audiounit target_name)
    message(STATUS "Skipping AudioUnit ${target_name} (AudioUnit v2 is only available on macOS)")
  endfunction()
  return()
endif()

include(MPlugDeploy)

function(mplug_add_audiounit target_name)
  cmake_parse_arguments(AU
    ""
    "PLUGIN_CLASS;DISPLAY_NAME;PLUGIN_HEADER;FACTORY_NAME;IDENTIFIER;MANUFACTURER;VENDOR;BUNDLE_NAME;SUBTYPE;TYPE;VERSION"
    "SOURCES"
    ${ARGN}
  )

  if(NOT AU_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_audiounit: PLUGIN_CLASS is required")
  endif()

  # Host-facing name (falls back to the class name).
  if(NOT AU_DISPLAY_NAME)
    set(AU_DISPLAY_NAME "${AU_PLUGIN_CLASS}")
  endif()

  if(NOT AU_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_audiounit: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT AU_FACTORY_NAME)
    set(AU_FACTORY_NAME "${AU_PLUGIN_CLASS}AUFactory")
  endif()

  if(NOT AU_IDENTIFIER)
    message(FATAL_ERROR "mplug_add_audiounit: IDENTIFIER is required (e.g., com.mplug.gain)")
  endif()

  if(NOT AU_MANUFACTURER)
    set(AU_MANUFACTURER "MPlg")
  endif()

  # Human-readable vendor for the host-facing "Vendor: Name" string; the
  # 4-char MANUFACTURER code stays the component's manufacturer OSType.
  if(NOT AU_VENDOR)
    set(AU_VENDOR "${AU_MANUFACTURER}")
  endif()

  # Artifact/bundle file name (free-form, e.g. "my-plug"); the C++ class keeps
  # naming code-level identifiers (factory functions, entry points).
  if(NOT AU_BUNDLE_NAME)
    set(AU_BUNDLE_NAME "${AU_PLUGIN_CLASS}")
  endif()

  if(NOT AU_SUBTYPE)
    message(FATAL_ERROR "mplug_add_audiounit: SUBTYPE is required (4-char code)")
  endif()

  if(NOT AU_TYPE)
    set(AU_TYPE "aufx")  # Effect by default
  endif()

  if(NOT AU_VERSION)
    set(AU_VERSION "1.0.0")
  endif()

  # Parse version for Info.plist
  string(REPLACE "." ";" VERSION_LIST ${AU_VERSION})
  list(GET VERSION_LIST 0 VERSION_MAJOR)
  list(GET VERSION_LIST 1 VERSION_MINOR)
  list(GET VERSION_LIST 2 VERSION_PATCH)
  math(EXPR AU_VERSION_HEX "(${VERSION_MAJOR} << 16) | (${VERSION_MINOR} << 8) | ${VERSION_PATCH}")

  # Configure Info.plist (use plugin class name, not target name with suffix)
  set(MPLUG_AU_BUNDLE_NAME ${AU_BUNDLE_NAME})
  # Host-facing name for the AudioComponents entry (free-form; may have spaces).
  set(MPLUG_AU_DISPLAY_NAME "${AU_DISPLAY_NAME}")
  set(MPLUG_AU_BUNDLE_IDENTIFIER ${AU_IDENTIFIER})
  set(MPLUG_AU_VERSION ${AU_VERSION})
  set(MPLUG_AU_VERSION_HEX ${AU_VERSION_HEX})
  set(MPLUG_AU_MANUFACTURER ${AU_MANUFACTURER})
  set(MPLUG_AU_VENDOR "${AU_VENDOR}")
  set(MPLUG_AU_SUBTYPE ${AU_SUBTYPE})
  set(MPLUG_AU_TYPE ${AU_TYPE})
  set(MPLUG_AU_FACTORY_NAME ${AU_FACTORY_NAME})

  set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/AudioUnit-Info.plist.in")
  if(NOT EXISTS "${INFO_PLIST_IN}")
    set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/AudioUnit-Info.plist.in")
  endif()

  set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-Info.plist")
  configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)

  # Generate unique view class name to avoid Objective-C runtime collisions
  set(AU_VIEW_CLASS "${AU_PLUGIN_CLASS}ViewFactory")

  # Generate the AudioUnit entry point source file (Objective-C++)
  set(AU_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_au_entry.mm")
  file(WRITE "${AU_ENTRY_FILE}"
"// Auto-generated AudioUnit entry point for ${AU_PLUGIN_CLASS}
#include \"${AU_PLUGIN_HEADER}\"
#include \"mplug_audiounit_factory.h\"

MPLUG_AUDIOUNIT_FULL(${AU_PLUGIN_CLASS}, ${AU_FACTORY_NAME}, \"${AU_IDENTIFIER}\", \"${AU_VIEW_CLASS}\")
")

  # Add Cocoa UI source for editor support
  set(AU_COCOAUI_SOURCE "${MPLUG_SOURCE_DIR}/src/formats/audiounit/mplug_audiounit_cocoaui.mm")

  # Create the AudioUnit bundle
  add_library(${target_name} MODULE ${AU_SOURCES} ${AU_ENTRY_FILE} ${AU_COCOAUI_SOURCE})

  set_target_properties(${target_name} PROPERTIES
    BUNDLE TRUE
    BUNDLE_EXTENSION "component"
    MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
    OUTPUT_NAME "${AU_BUNDLE_NAME}"
    XCODE_ATTRIBUTE_WRAPPER_EXTENSION "component"
    XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    XCODE_ATTRIBUTE_CLANG_ENABLE_OBJC_ARC "YES"
  )

  target_link_libraries(${target_name}
    PRIVATE
      choc
      "-framework AudioToolbox"
      "-framework AudioUnit"
      "-framework Cocoa"
      "-framework CoreAudio"
      "-framework CoreFoundation"
      "-framework Foundation"
  )

  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/audiounit
  )

  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_AUDIOUNIT=1
      MPLUG_AU_VIEW_CLASS=${AU_VIEW_CLASS}
  )

  # Generate PkgInfo for non-Xcode builds
  if(NOT CMAKE_GENERATOR MATCHES "Xcode")
    set(PKGINFO_FILE "${CMAKE_CURRENT_BINARY_DIR}/PkgInfo")
    file(WRITE "${PKGINFO_FILE}" "BNDL????")

    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy
        "${PKGINFO_FILE}"
        "$<TARGET_BUNDLE_CONTENT_DIR:${target_name}>/PkgInfo"
      COMMENT "Copying PkgInfo to bundle"
    )
  endif()

  # Add plugin icon to bundle
  set(PLUGIN_ICON_FILE "${MPLUG_SOURCE_DIR}/cmake/templates/icons/mac.icns")
  if(EXISTS "${PLUGIN_ICON_FILE}")
    set_source_files_properties("${PLUGIN_ICON_FILE}" PROPERTIES
      MACOSX_PACKAGE_LOCATION "Resources"
    )
    target_sources(${target_name} PRIVATE "${PLUGIN_ICON_FILE}")
  endif()

  # Deploy plugin to system folder (if enabled)
  mplug_deploy_plugin(${target_name}
    FORMAT AU
    BUNDLE_PATH "$<TARGET_BUNDLE_DIR:${target_name}>"
    PLUGIN_NAME "${AU_BUNDLE_NAME}.component"
  )

endfunction()
