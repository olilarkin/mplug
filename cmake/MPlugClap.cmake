# MPlugClap.cmake
# CMake module for creating CLAP plugin bundles

include(MPlugDeploy)

function(mplug_add_clap target_name)
  cmake_parse_arguments(CLAP
    ""
    "PLUGIN_CLASS;DISPLAY_NAME;PLUGIN_HEADER;PLUGIN_ID;BUNDLE_NAME;VENDOR;URL;VERSION;DESCRIPTION"
    "SOURCES;FEATURES"
    ${ARGN}
  )

  if(NOT CLAP_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_clap: PLUGIN_CLASS is required")
  endif()

  # Host-facing name (falls back to the class name).
  if(NOT CLAP_DISPLAY_NAME)
    set(CLAP_DISPLAY_NAME "${CLAP_PLUGIN_CLASS}")
  endif()

  if(NOT CLAP_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_clap: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT CLAP_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_clap: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT CLAP_VENDOR)
    set(CLAP_VENDOR "MPlug")
  endif()

  # Artifact/bundle file name (free-form, e.g. "my-plug"); the C++ class keeps
  # naming code-level identifiers (factory functions, entry points).
  if(NOT CLAP_BUNDLE_NAME)
    set(CLAP_BUNDLE_NAME "${CLAP_PLUGIN_CLASS}")
  endif()

  if(NOT CLAP_URL)
    set(CLAP_URL "")
  endif()

  if(NOT CLAP_VERSION)
    set(CLAP_VERSION "1.0.0")
  endif()

  if(NOT CLAP_DESCRIPTION)
    set(CLAP_DESCRIPTION "")
  endif()

  # Build features string for the macro
  # Format: "feature1", "feature2", (each followed by comma)
  set(FEATURES_STRING "")
  if(CLAP_FEATURES)
    foreach(feature ${CLAP_FEATURES})
      string(APPEND FEATURES_STRING "\"${feature}\", ")
    endforeach()
  else()
    # Auto-detect: default to audio-effect if not specified
    string(APPEND FEATURES_STRING "\"audio-effect\", ")
  endif()

  # Generate the CLAP entry point source file
  set(CLAP_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_clap_entry.cpp")
  file(WRITE "${CLAP_ENTRY_FILE}"
"// Auto-generated CLAP entry point for ${CLAP_PLUGIN_CLASS}
#include \"${CLAP_PLUGIN_HEADER}\"
#include \"mplug_clap_factory.h\"

MPLUG_CLAP(${CLAP_PLUGIN_CLASS})
")

  # Create the CLAP plugin as a shared library
  add_library(${target_name} MODULE ${CLAP_SOURCES} ${CLAP_ENTRY_FILE})

  # On macOS, CLAP plugins are bundles with .clap extension
  if(APPLE)
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "clap"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${CLAP_BUNDLE_NAME}"
      XCODE_ATTRIBUTE_WRAPPER_EXTENSION "clap"
      XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    )

    # Configure Info.plist for macOS bundle
    set(MPLUG_CLAP_BUNDLE_NAME ${CLAP_BUNDLE_NAME})
    set(MPLUG_CLAP_BUNDLE_IDENTIFIER ${CLAP_PLUGIN_ID})
    set(MPLUG_CLAP_VERSION ${CLAP_VERSION})

    set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/Clap-Info.plist.in")
    if(NOT EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/Clap-Info.plist.in")
    endif()

    if(EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-Clap-Info.plist")
      configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
      )
    endif()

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
  else()
    # On Linux/Windows, CLAP plugins are .clap shared libraries. Set OUTPUT_NAME
    # to the plugin class (as on macOS) so the file is "<Class>.clap" rather than
    # the raw target name ("<Class>Clap.clap").
    # Set the per-config *_<CONFIG> output-dir variants too (mirroring VST3), not
    # just the config-agnostic one. On multi-config generators (Visual Studio,
    # used for the Windows ARM64/ARM64EC cross-builds) CMake otherwise appends the
    # config name, landing the .clap in out/Release/ instead of out/ — diverging
    # from the flat out/ layout the single-config Ninja x64 build produces.
    set_target_properties(${target_name} PROPERTIES
      PREFIX ""
      SUFFIX ".clap"
      OUTPUT_NAME "${CLAP_BUNDLE_NAME}"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/out"
      LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/out"
      LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/out"
      LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/out"
      # The loadable module is out/<Class>.clap. MSVC also emits an unused import
      # lib/.exp; give it a unique name AND a build-dir home so it neither
      # collides with the VST3's "<Class>.lib"/".exp" nor pollutes out/.
      ARCHIVE_OUTPUT_NAME "${target_name}"
      ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/import-lib"
      ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_BINARY_DIR}/import-lib"
      ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_BINARY_DIR}/import-lib"
      ARCHIVE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_CURRENT_BINARY_DIR}/import-lib"
      ARCHIVE_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_CURRENT_BINARY_DIR}/import-lib"
    )
  endif()

  # Link dependencies
  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Add include paths (including current source dir for plugin header)
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/clap
      ${MPLUG_SOURCE_DIR}/modules/clap/include
      ${MPLUG_SOURCE_DIR}/modules/clap-helpers/include
  )

  # Define metadata as preprocessor macros
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_CLAP=1
      MPLUG_CLAP_ID="${CLAP_PLUGIN_ID}"
      MPLUG_CLAP_NAME="${CLAP_DISPLAY_NAME}"
      MPLUG_CLAP_VENDOR="${CLAP_VENDOR}"
      MPLUG_CLAP_URL="${CLAP_URL}"
      MPLUG_CLAP_VERSION="${CLAP_VERSION}"
      MPLUG_CLAP_DESCRIPTION="${CLAP_DESCRIPTION}"
      MPLUG_CLAP_FEATURES=${FEATURES_STRING}
  )

  # Deploy plugin to system folder (if enabled)
  if(APPLE)
    set(CLAP_BUNDLE_PATH "$<TARGET_BUNDLE_DIR:${target_name}>")
  else()
    set(CLAP_BUNDLE_PATH "$<TARGET_FILE:${target_name}>")
  endif()

  mplug_deploy_plugin(${target_name}
    FORMAT CLAP
    BUNDLE_PATH "${CLAP_BUNDLE_PATH}"
    PLUGIN_NAME "${CLAP_BUNDLE_NAME}.clap"
  )

endfunction()
