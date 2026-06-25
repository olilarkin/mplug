# MPlugVST2.cmake
# CMake module for creating VST2 plugin bundles

include(MPlugDeploy)

# User-configurable VST2 SDK path (empty = VST2 disabled)
set(MPLUG_VST2_SDK_DIR "" CACHE PATH "Path to VST2 SDK (directory containing aeffectx.h)")

# Check if VST2 SDK is available
if(NOT MPLUG_VST2_SDK_DIR OR NOT EXISTS "${MPLUG_VST2_SDK_DIR}/aeffectx.h")
  if(MPLUG_VST2_SDK_DIR)
    message(WARNING "VST2 SDK not found at ${MPLUG_VST2_SDK_DIR} (looking for aeffectx.h)")
  endif()

  # Stub function when VST2 is not available
  function(mplug_add_vst2 target_name)
  endfunction()

  return()
endif()

message(STATUS "[MPlug] VST2 SDK found at ${MPLUG_VST2_SDK_DIR}")

function(mplug_add_vst2 target_name)
  cmake_parse_arguments(VST2
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;VENDOR;VERSION;UNIQUE_ID"
    "SOURCES"
    ${ARGN}
  )

  if(NOT VST2_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_vst2: PLUGIN_CLASS is required")
  endif()

  if(NOT VST2_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_vst2: PLUGIN_HEADER is required")
  endif()

  if(NOT VST2_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_vst2: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT VST2_UNIQUE_ID)
    message(FATAL_ERROR "mplug_add_vst2: UNIQUE_ID is required (4-char code, e.g., \"gain\")")
  endif()

  if(NOT VST2_VENDOR)
    set(VST2_VENDOR "MPlug")
  endif()

  if(NOT VST2_VERSION)
    set(VST2_VERSION "1.0.0")
  endif()

  # Convert 4-char UNIQUE_ID string to CCONST arguments
  string(LENGTH "${VST2_UNIQUE_ID}" _uid_len)
  if(NOT _uid_len EQUAL 4)
    message(FATAL_ERROR "mplug_add_vst2: UNIQUE_ID must be exactly 4 characters, got '${VST2_UNIQUE_ID}' (${_uid_len} chars)")
  endif()

  string(SUBSTRING "${VST2_UNIQUE_ID}" 0 1 _uid_0)
  string(SUBSTRING "${VST2_UNIQUE_ID}" 1 1 _uid_1)
  string(SUBSTRING "${VST2_UNIQUE_ID}" 2 1 _uid_2)
  string(SUBSTRING "${VST2_UNIQUE_ID}" 3 1 _uid_3)

  # Generate the VST2 entry point source file
  set(VST2_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_vst2_entry.cpp")
  file(WRITE "${VST2_ENTRY_FILE}"
"// Auto-generated VST2 entry point for ${VST2_PLUGIN_CLASS}
#include \"${VST2_PLUGIN_HEADER}\"
#include \"mplug_vst2_main.h\"

MPLUG_VST2(
  ${VST2_PLUGIN_CLASS},
  CCONST('${_uid_0}', '${_uid_1}', '${_uid_2}', '${_uid_3}'),
  \"${VST2_VENDOR}\",
  \"${VST2_VERSION}\"
)
")

  # Create the VST2 plugin as a shared library (MODULE)
  add_library(${target_name} MODULE
    ${VST2_SOURCES}
    ${VST2_ENTRY_FILE}
  )

  # Set C++20 standard
  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/vst2
      ${MPLUG_VST2_SDK_DIR}
  )

  # Link dependencies
  target_link_libraries(${target_name} PRIVATE choc)

  # Compile definition
  target_compile_definitions(${target_name} PRIVATE MPLUG_BUILDING_VST2=1)

  # Platform-specific bundle configuration
  if(APPLE)
    # macOS: .vst bundle
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "vst"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${VST2_PLUGIN_CLASS}"
      XCODE_ATTRIBUTE_WRAPPER_EXTENSION "vst"
      XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    )

    # Configure Info.plist
    set(MPLUG_VST2_BUNDLE_NAME ${VST2_PLUGIN_CLASS})
    set(MPLUG_VST2_BUNDLE_ID ${VST2_PLUGIN_ID})
    set(MPLUG_VST2_VERSION ${VST2_VERSION})

    set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/VST2-Info.plist.in")
    if(NOT EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/VST2-Info.plist.in")
    endif()

    if(EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-VST2-Info.plist")
      configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
      )
    endif()

    # Generate PkgInfo for non-Xcode builds
    if(NOT CMAKE_GENERATOR MATCHES "Xcode")
      set(PKGINFO_FILE "${CMAKE_CURRENT_BINARY_DIR}/VST2_PkgInfo")
      file(WRITE "${PKGINFO_FILE}" "BNDL????")

      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
          "${PKGINFO_FILE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${target_name}>/PkgInfo"
        COMMENT "Copying PkgInfo to VST2 bundle"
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

  elseif(WIN32)
    # Windows: .dll
    set_target_properties(${target_name} PROPERTIES
      OUTPUT_NAME "${VST2_PLUGIN_CLASS}"
      SUFFIX ".dll"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/vst2"
      LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/out/vst2"
      LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/out/vst2"
      LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/out/vst2"
      LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/out/vst2"
    )

  else()
    # Linux: .so
    set_target_properties(${target_name} PROPERTIES
      OUTPUT_NAME "${VST2_PLUGIN_CLASS}"
      PREFIX ""
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/vst2"
    )
  endif()

  # Suppress warnings from VST2 SDK legacy code
  target_compile_options(${target_name} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-multichar>
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-four-char-constants>
  )

  # Set default symbol visibility to hidden (only entry point is exported)
  if(NOT WIN32)
    target_compile_options(${target_name} PRIVATE -fvisibility=hidden)
  endif()

  # Deploy plugin to system folder (if enabled)
  if(APPLE)
    set(VST2_BUNDLE_PATH "$<TARGET_BUNDLE_DIR:${target_name}>")
    set(VST2_PLUGIN_NAME "${VST2_PLUGIN_CLASS}.vst")
  else()
    set(VST2_BUNDLE_PATH "${CMAKE_BINARY_DIR}/out/vst2/${VST2_PLUGIN_CLASS}$<TARGET_FILE_SUFFIX:${target_name}>")
    set(VST2_PLUGIN_NAME "${VST2_PLUGIN_CLASS}$<TARGET_FILE_SUFFIX:${target_name}>")
  endif()

  mplug_deploy_plugin(${target_name}
    FORMAT VST2
    BUNDLE_PATH "${VST2_BUNDLE_PATH}"
    PLUGIN_NAME "${VST2_PLUGIN_NAME}"
  )

endfunction()
