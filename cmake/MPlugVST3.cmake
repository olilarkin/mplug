# MPlugVST3.cmake
# CMake module for creating VST3 plugin bundles

include(MPlugDeploy)

# Among Apple platforms VST3 is macOS-only: the SDK's Apple support links Cocoa
if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  function(mplug_add_vst3 target_name)
    message(STATUS "Skipping VST3 ${target_name} (not available on ${CMAKE_SYSTEM_NAME})")
  endfunction()
  return()
endif()

# Define VST3 SDK paths
set(VST3_SDK_DIR "${MPLUG_SOURCE_DIR}/modules/vst3sdk")

# Check if VST3 SDK exists
if(NOT EXISTS "${VST3_SDK_DIR}/pluginterfaces")
  message(WARNING "VST3 SDK not found at ${VST3_SDK_DIR}. Run 'git submodule update --init --recursive'")
  return()
endif()

# Create VST3 SDK static library (compiled once, linked by all plugins)
if(NOT TARGET mplug_vst3_sdk)
  add_library(mplug_vst3_sdk STATIC
    # Base sources
    ${VST3_SDK_DIR}/base/source/baseiids.cpp
    ${VST3_SDK_DIR}/base/source/fobject.cpp
    ${VST3_SDK_DIR}/base/source/fstring.cpp
    ${VST3_SDK_DIR}/base/source/updatehandler.cpp
    ${VST3_SDK_DIR}/base/thread/source/flock.cpp
    # Plug interfaces
    ${VST3_SDK_DIR}/pluginterfaces/base/funknown.cpp
    ${VST3_SDK_DIR}/pluginterfaces/base/ustring.cpp
    ${VST3_SDK_DIR}/pluginterfaces/base/coreiids.cpp
    # Common
    ${VST3_SDK_DIR}/public.sdk/source/common/commoniids.cpp
    ${VST3_SDK_DIR}/public.sdk/source/common/pluginview.cpp
    # VST (note: vstsinglecomponenteffect.cpp includes vsteditcontroller.cpp)
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstbus.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstcomponent.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstcomponentbase.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstinitiids.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstparameters.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
    # Factory
    ${VST3_SDK_DIR}/public.sdk/source/main/pluginfactory.cpp
  )

  target_include_directories(mplug_vst3_sdk
    PUBLIC
      ${VST3_SDK_DIR}
      ${VST3_SDK_DIR}/pluginterfaces
      ${VST3_SDK_DIR}/public.sdk
      ${VST3_SDK_DIR}/public.sdk/source
      ${VST3_SDK_DIR}/base
  )

  # Always use RELEASE for VST3 SDK to avoid debug assertions
  target_compile_definitions(mplug_vst3_sdk PUBLIC RELEASE=1)
  target_compile_features(mplug_vst3_sdk PUBLIC cxx_std_20)

  # Position Independent Code required on Linux (static lib linked into shared .so)
  set_target_properties(mplug_vst3_sdk PROPERTIES POSITION_INDEPENDENT_CODE ON)

  if(APPLE)
    target_link_libraries(mplug_vst3_sdk PUBLIC "-framework Cocoa")
  endif()
endif()

# Platform-specific entry point source (must be per-plugin due to module init)
if(APPLE)
  set(VST3_SDK_ENTRY_SOURCE ${VST3_SDK_DIR}/public.sdk/source/main/macmain.cpp)
elseif(WIN32)
  set(VST3_SDK_ENTRY_SOURCE ${VST3_SDK_DIR}/public.sdk/source/main/dllmain.cpp)
else()
  set(VST3_SDK_ENTRY_SOURCE ${VST3_SDK_DIR}/public.sdk/source/main/linuxmain.cpp)
endif()

function(mplug_add_vst3 target_name)
  cmake_parse_arguments(VST3
    ""
    "PLUGIN_CLASS;DISPLAY_NAME;PLUGIN_HEADER;PLUGIN_ID;BUNDLE_NAME;VENDOR;URL;EMAIL;VERSION;CATEGORY"
    "SOURCES"
    ${ARGN}
  )

  if(NOT VST3_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_vst3: PLUGIN_CLASS is required")
  endif()

  # Host-facing name (falls back to the class name).
  if(NOT VST3_DISPLAY_NAME)
    set(VST3_DISPLAY_NAME "${VST3_PLUGIN_CLASS}")
  endif()

  if(NOT VST3_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_vst3: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT VST3_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_vst3: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT VST3_VENDOR)
    set(VST3_VENDOR "MPlug")
  endif()

  # Artifact/bundle file name (free-form, e.g. "my-plug"); the C++ class keeps
  # naming code-level identifiers (factory functions, entry points).
  if(NOT VST3_BUNDLE_NAME)
    set(VST3_BUNDLE_NAME "${VST3_PLUGIN_CLASS}")
  endif()

  if(NOT VST3_URL)
    set(VST3_URL "https://github.com/mplug")
  endif()

  if(NOT VST3_EMAIL)
    set(VST3_EMAIL "info@mplug.dev")
  endif()

  if(NOT VST3_VERSION)
    set(VST3_VERSION "1.0.0")
  endif()

  if(NOT VST3_CATEGORY)
    set(VST3_CATEGORY "Fx")
  endif()

  # Generate unique FUID from plugin ID using a simple hash
  # This creates deterministic but unique IDs from the string
  string(MD5 PLUGIN_HASH "${VST3_PLUGIN_ID}")
  string(SUBSTRING "${PLUGIN_HASH}" 0 8 FUID_A)
  string(SUBSTRING "${PLUGIN_HASH}" 8 8 FUID_B)
  string(SUBSTRING "${PLUGIN_HASH}" 16 8 FUID_C)
  string(SUBSTRING "${PLUGIN_HASH}" 24 8 FUID_D)

  # Generate the VST3 entry point source file
  set(VST3_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_vst3_entry.cpp")
  file(WRITE "${VST3_ENTRY_FILE}"
"// Auto-generated VST3 entry point for ${VST3_PLUGIN_CLASS}
#include \"${VST3_PLUGIN_HEADER}\"
#include \"mplug_vst3_factory.h\"

// Required by VST3 SDK's platform entry points
bool InitModule() { return true; }
bool DeinitModule() { return true; }

MPLUG_VST3(
  ${VST3_PLUGIN_CLASS},
  (0x${FUID_A}, 0x${FUID_B}, 0x${FUID_C}, 0x${FUID_D}),
  \"${VST3_DISPLAY_NAME}\",
  \"${VST3_CATEGORY}\",
  \"${VST3_VERSION}\",
  \"${VST3_VENDOR}\",
  \"${VST3_URL}\",
  \"${VST3_EMAIL}\"
)
")

  # Create the VST3 plugin as a shared library
  # Only plugin sources + entry point; SDK is linked as static library
  add_library(${target_name} MODULE
    ${VST3_SOURCES}
    ${VST3_ENTRY_FILE}
    ${VST3_SDK_ENTRY_SOURCE}
  )

  # Set C++20 standard
  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Platform-specific bundle configuration
  if(APPLE)
    # macOS: .vst3 bundle
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "vst3"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${VST3_BUNDLE_NAME}"
      XCODE_ATTRIBUTE_WRAPPER_EXTENSION "vst3"
      XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    )

    # Configure Info.plist for macOS bundle
    set(MPLUG_VST3_BUNDLE_NAME ${VST3_BUNDLE_NAME})
    set(MPLUG_VST3_BUNDLE_ID ${VST3_PLUGIN_ID})
    set(MPLUG_VST3_VERSION ${VST3_VERSION})

    set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/VST3-Info.plist.in")
    if(NOT EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/VST3-Info.plist.in")
    endif()

    if(EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-VST3-Info.plist")
      configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
      )
    endif()

    # Generate PkgInfo for non-Xcode builds
    if(NOT CMAKE_GENERATOR MATCHES "Xcode")
      set(PKGINFO_FILE "${CMAKE_CURRENT_BINARY_DIR}/VST3_PkgInfo")
      file(WRITE "${PKGINFO_FILE}" "BNDL????")

      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
          "${PKGINFO_FILE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${target_name}>/PkgInfo"
        COMMENT "Copying PkgInfo to VST3 bundle"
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
    # Windows: .vst3 bundle structure
    # Determine architecture based on generator platform or system processor.
    # ARM64EC gets its own spec-correct folder (arm64ec-win) so it can ship
    # alongside a native x64 slice in the same multi-arch bundle. x64 hosts on
    # ARM Windows load it via the OS's ARM64EC support.
    if(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
      set(VST3_ARCH "arm64-win")
    elseif(CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64EC")
      set(VST3_ARCH "arm64ec-win")
    elseif(CMAKE_GENERATOR_PLATFORM STREQUAL "Win32")
      set(VST3_ARCH "x86-win")
    elseif(CMAKE_GENERATOR_PLATFORM STREQUAL "x64")
      set(VST3_ARCH "x86_64-win")
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
      set(VST3_ARCH "arm64-win")
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
      set(VST3_ARCH "x86_64-win")
    else()
      set(VST3_ARCH "x86-win")
    endif()

    # Build directly into bundle structure
    set(VST3_OUTPUT_DIR "${CMAKE_BINARY_DIR}/out/${VST3_BUNDLE_NAME}.vst3/Contents/${VST3_ARCH}")

    set_target_properties(${target_name} PROPERTIES
      OUTPUT_NAME "${VST3_BUNDLE_NAME}"
      SUFFIX ".vst3"
      LIBRARY_OUTPUT_DIRECTORY "${VST3_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_DEBUG "${VST3_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_RELEASE "${VST3_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${VST3_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${VST3_OUTPUT_DIR}"
    )

    # Create Resources folder for bundle completeness
    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "${CMAKE_BINARY_DIR}/out/${VST3_BUNDLE_NAME}.vst3/Contents/Resources"
      COMMENT "Creating VST3 bundle structure for ${VST3_PLUGIN_CLASS}"
    )

  else()
    # Linux: .vst3 bundle structure
    # Determine architecture
    execute_process(
      COMMAND uname -m
      OUTPUT_VARIABLE LINUX_ARCH
      OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    set(VST3_ARCH "${LINUX_ARCH}-linux")

    # Build directly into bundle structure
    set(VST3_OUTPUT_DIR "${CMAKE_BINARY_DIR}/out/${VST3_BUNDLE_NAME}.vst3/Contents/${VST3_ARCH}")

    set_target_properties(${target_name} PROPERTIES
      PREFIX ""
      OUTPUT_NAME "${VST3_BUNDLE_NAME}"
      SUFFIX ".so"
      LIBRARY_OUTPUT_DIRECTORY "${VST3_OUTPUT_DIR}"
    )

    # Create Resources folder
    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory
        "${CMAKE_BINARY_DIR}/out/${VST3_BUNDLE_NAME}.vst3/Contents/Resources"
      COMMENT "Creating VST3 bundle structure for ${VST3_PLUGIN_CLASS}"
    )
  endif()

  # Link dependencies (SDK library provides include paths and definitions)
  target_link_libraries(${target_name}
    PRIVATE
      mplug_vst3_sdk
      choc
  )

  # Add plugin-specific include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/vst3
  )

  target_compile_definitions(${target_name} PRIVATE MPLUG_BUILDING_VST3=1)

  # Deploy plugin to system folder (if enabled)
  if(APPLE)
    set(VST3_BUNDLE_PATH "$<TARGET_BUNDLE_DIR:${target_name}>")
  else()
    set(VST3_BUNDLE_PATH "${CMAKE_BINARY_DIR}/out/${VST3_BUNDLE_NAME}.vst3")
  endif()

  mplug_deploy_plugin(${target_name}
    FORMAT VST3
    BUNDLE_PATH "${VST3_BUNDLE_PATH}"
    PLUGIN_NAME "${VST3_BUNDLE_NAME}.vst3"
  )

endfunction()
