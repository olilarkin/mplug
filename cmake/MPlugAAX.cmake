# MPlugAAX.cmake
# CMake module for creating AAX plugin bundles

include(MPlugDeploy)

# User-configurable AAX SDK path (empty = AAX disabled)
set(MPLUG_AAX_SDK_DIR "" CACHE PATH "Path to AAX SDK (empty to disable AAX)")

# AAX is only supported on macOS and Windows
if(NOT APPLE AND NOT WIN32)
  function(mplug_add_aax target_name)
  endfunction()
  return()
endif()

# Check if AAX SDK is available
if(NOT MPLUG_AAX_SDK_DIR OR NOT EXISTS "${MPLUG_AAX_SDK_DIR}/Interfaces/AAX.h")
  if(MPLUG_AAX_SDK_DIR)
    message(WARNING "AAX SDK not found at ${MPLUG_AAX_SDK_DIR}")
  endif()

  # Stub function when AAX is not available
  function(mplug_add_aax target_name)
  endfunction()

  return()
endif()

message(STATUS "[MPlug] AAX SDK found at ${MPLUG_AAX_SDK_DIR}")

# Build AAXLibrary via add_subdirectory (compiled once, linked by all plugins)
if(NOT TARGET AAXLibrary)
  set(AAX_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(AAX_BUILD_PTSL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(AAX_BUILD_TI_INTERFACE OFF CACHE BOOL "" FORCE)
  set(AAX_BUILD_JUCE_GUI_EXTENSION OFF CACHE BOOL "" FORCE)
  set(AAX_BUILD_LIBRARY ON CACHE BOOL "" FORCE)
  add_subdirectory("${MPLUG_AAX_SDK_DIR}" "${CMAKE_BINARY_DIR}/_aax_sdk" EXCLUDE_FROM_ALL)
endif()

# Build AAX_CMonolithicParameters extension as a static library
if(NOT TARGET mplug_aax_monolithic)
  add_library(mplug_aax_monolithic STATIC
    "${MPLUG_AAX_SDK_DIR}/Extensions/Topology/AAX_CMonolithicParameters.cpp"
  )
  target_include_directories(mplug_aax_monolithic
    PUBLIC
      "${MPLUG_AAX_SDK_DIR}/Extensions/Topology"
  )
  target_link_libraries(mplug_aax_monolithic PUBLIC AAXLibrary)
  target_compile_features(mplug_aax_monolithic PUBLIC cxx_std_20)
  set_target_properties(mplug_aax_monolithic PROPERTIES POSITION_INDEPENDENT_CODE ON)

  # Suppress multichar warnings from AAX SDK
  target_compile_options(mplug_aax_monolithic PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-multichar>
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-four-char-constants>
  )
endif()

function(mplug_add_aax target_name)
  cmake_parse_arguments(AAX
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;VENDOR;VERSION;CATEGORY;MANUFACTURER_ID;PRODUCT_ID;TYPE_ID"
    "SOURCES"
    ${ARGN}
  )

  if(NOT AAX_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_aax: PLUGIN_CLASS is required")
  endif()

  if(NOT AAX_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_aax: PLUGIN_HEADER is required")
  endif()

  if(NOT AAX_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_aax: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT AAX_VENDOR)
    set(AAX_VENDOR "MPlug")
  endif()

  if(NOT AAX_VERSION)
    set(AAX_VERSION "1.0.0")
  endif()

  if(NOT AAX_CATEGORY)
    set(AAX_CATEGORY "AAX_ePlugInCategory_None")
  endif()

  if(NOT AAX_MANUFACTURER_ID)
    set(AAX_MANUFACTURER_ID "MPlg")
  endif()

  if(NOT AAX_PRODUCT_ID)
    set(AAX_PRODUCT_ID "none")
  endif()

  if(NOT AAX_TYPE_ID)
    set(AAX_TYPE_ID "none")
  endif()

  # Generate the AAX entry point source file
  set(AAX_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_aax_entry.cpp")
  file(WRITE "${AAX_ENTRY_FILE}"
"// Auto-generated AAX entry point for ${AAX_PLUGIN_CLASS}
#include \"${AAX_PLUGIN_HEADER}\"
#include \"mplug_aax_factory.h\"

MPLUG_AAX(
  ${AAX_PLUGIN_CLASS},
  '${AAX_MANUFACTURER_ID}',
  '${AAX_PRODUCT_ID}',
  '${AAX_TYPE_ID}',
  ${AAX_CATEGORY},
  \"${AAX_PLUGIN_CLASS}\",
  \"${AAX_VENDOR}\",
  \"${AAX_VERSION}\"
)
")

  # Create the AAX plugin as a shared library (MODULE)
  add_library(${target_name} MODULE
    ${AAX_SOURCES}
    ${AAX_ENTRY_FILE}
    $<TARGET_OBJECTS:AAX_Export>
  )

  # Set C++20 standard
  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Platform-specific bundle configuration
  if(APPLE)
    # macOS: .aaxplugin bundle
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "aaxplugin"
      LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out"
      OUTPUT_NAME "${AAX_PLUGIN_CLASS}"
      XCODE_ATTRIBUTE_WRAPPER_EXTENSION "aaxplugin"
      XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    )

    # Configure Info.plist for macOS bundle
    set(MPLUG_AAX_BUNDLE_NAME ${AAX_PLUGIN_CLASS})
    set(MPLUG_AAX_BUNDLE_ID ${AAX_PLUGIN_ID})
    set(MPLUG_AAX_VERSION ${AAX_VERSION})

    set(INFO_PLIST_IN "${CMAKE_CURRENT_SOURCE_DIR}/resources/AAX-Info.plist.in")
    if(NOT EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_IN "${MPLUG_SOURCE_DIR}/cmake/templates/AAX-Info.plist.in")
    endif()

    if(EXISTS "${INFO_PLIST_IN}")
      set(INFO_PLIST_OUT "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-AAX-Info.plist")
      configure_file("${INFO_PLIST_IN}" "${INFO_PLIST_OUT}" @ONLY)
      set_target_properties(${target_name} PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${INFO_PLIST_OUT}"
      )
    endif()

    # Generate PkgInfo for non-Xcode builds
    if(NOT CMAKE_GENERATOR MATCHES "Xcode")
      set(PKGINFO_FILE "${CMAKE_CURRENT_BINARY_DIR}/AAX_PkgInfo")
      file(WRITE "${PKGINFO_FILE}" "TDMwPTul")

      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
          "${PKGINFO_FILE}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${target_name}>/PkgInfo"
        COMMENT "Copying PkgInfo to AAX bundle"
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
    # Windows: .aaxplugin bundle structure (matches AAX SDK CreatePackage.bat)
    set(AAX_BUNDLE_DIR "${CMAKE_BINARY_DIR}/out/${AAX_PLUGIN_CLASS}.aaxplugin")
    set(AAX_OUTPUT_DIR "${AAX_BUNDLE_DIR}/Contents/x64")

    set_target_properties(${target_name} PROPERTIES
      OUTPUT_NAME "${AAX_PLUGIN_CLASS}"
      SUFFIX ".aaxplugin"
      LIBRARY_OUTPUT_DIRECTORY "${AAX_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_DEBUG "${AAX_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_RELEASE "${AAX_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${AAX_OUTPUT_DIR}"
      LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${AAX_OUTPUT_DIR}"
    )

    # Generate desktop.ini at configure time (copied to bundle in post-build)
    set(AAX_DESKTOP_INI "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_desktop.ini")
    file(WRITE "${AAX_DESKTOP_INI}"
"[.ShellClassInfo]\nIconResource=PlugIn.ico,0\n;For compatibility with Windows XP\nIconFile=PlugIn.ico\nIconIndex=0\n")

    # Create bundle structure, copy icon and desktop.ini
    set(AAX_SDK_ICON "${MPLUG_AAX_SDK_DIR}/Utilities/PlugIn.ico")
    add_custom_command(TARGET ${target_name} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${AAX_BUNDLE_DIR}/Contents/Resources"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${AAX_SDK_ICON}" "${AAX_BUNDLE_DIR}/PlugIn.ico"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${AAX_DESKTOP_INI}" "${AAX_BUNDLE_DIR}/desktop.ini"
      COMMAND attrib +h +r +s "${AAX_BUNDLE_DIR}/PlugIn.ico"
      COMMAND attrib +h +r +s "${AAX_BUNDLE_DIR}/desktop.ini"
      COMMENT "Creating AAX bundle structure for ${AAX_PLUGIN_CLASS}"
    )
  endif()

  # Link dependencies
  target_link_libraries(${target_name}
    PRIVATE
      mplug_aax_monolithic
      choc
  )

  # Add plugin-specific include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/aax
  )

  target_compile_definitions(${target_name} PRIVATE MPLUG_BUILDING_AAX=1)

  # Suppress multichar warnings in plugin code (AAX uses fourcc constants)
  target_compile_options(${target_name} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-multichar>
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wno-four-char-constants>
  )

  # Deploy plugin to system folder (if enabled)
  if(APPLE)
    set(AAX_BUNDLE_PATH "$<TARGET_BUNDLE_DIR:${target_name}>")
  else()
    set(AAX_BUNDLE_PATH "${CMAKE_BINARY_DIR}/out/${AAX_PLUGIN_CLASS}.aaxplugin")
  endif()

  mplug_deploy_plugin(${target_name}
    FORMAT AAX
    BUNDLE_PATH "${AAX_BUNDLE_PATH}"
    PLUGIN_NAME "${AAX_PLUGIN_CLASS}.aaxplugin"
  )

endfunction()
