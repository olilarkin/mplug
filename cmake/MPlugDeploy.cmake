# MPlugDeploy.cmake
# Unified plugin deployment system for all formats
#
# Usage:
#   include(MPlugDeploy)
#   mplug_deploy_plugin(target FORMAT VST3 BUNDLE_PATH "${bundle_path}")
#
# Options (set before including this module or via cmake -D):
#   MPLUG_DEPLOY_PLUGINS     - Enable plugin deployment (default: OFF)
#   MPLUG_DEPLOY_METHOD      - SYMLINK or COPY (default: SYMLINK)
#   MPLUG_VST3_DEPLOY_PATH   - Override VST3 deployment path
#   MPLUG_CLAP_DEPLOY_PATH   - Override CLAP deployment path
#   MPLUG_AU_DEPLOY_PATH     - Override AudioUnit deployment path
#   MPLUG_VST2_DEPLOY_PATH   - Override VST2 deployment path

# Global deployment options
option(MPLUG_DEPLOY_PLUGINS "Deploy built plugins to system directories" OFF)
set(MPLUG_DEPLOY_METHOD "SYMLINK" CACHE STRING "Deployment method: SYMLINK or COPY")
set_property(CACHE MPLUG_DEPLOY_METHOD PROPERTY STRINGS "SYMLINK" "COPY")

# User-overridable paths (empty = use platform default)
set(MPLUG_VST3_DEPLOY_PATH "" CACHE PATH "Override default VST3 deployment path")
set(MPLUG_CLAP_DEPLOY_PATH "" CACHE PATH "Override default CLAP deployment path")
set(MPLUG_AU_DEPLOY_PATH "" CACHE PATH "Override default AudioUnit deployment path")
set(MPLUG_VST2_DEPLOY_PATH "" CACHE PATH "Override default VST2 deployment path")
set(MPLUG_AAX_DEPLOY_PATH "" CACHE PATH "Override default AAX deployment path")
set(MPLUG_MAX_DEPLOY_PATH "" CACHE PATH "Override Max/MSP deployment path")

#------------------------------------------------------------------------------
# Get default deployment path for a format on the current platform
#------------------------------------------------------------------------------
function(mplug_get_default_deploy_path format out_var)
  if(APPLE)
    if(format STREQUAL "VST2")
      set(path "$ENV{HOME}/Library/Audio/Plug-Ins/VST")
    elseif(format STREQUAL "VST3")
      set(path "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
    elseif(format STREQUAL "CLAP")
      set(path "$ENV{HOME}/Library/Audio/Plug-Ins/CLAP")
    elseif(format STREQUAL "AU")
      set(path "$ENV{HOME}/Library/Audio/Plug-Ins/Components")
    elseif(format STREQUAL "AAX")
      set(path "/Library/Application Support/Avid/Audio/Plug-Ins")
    elseif(format STREQUAL "MAX")
      set(path "")
    else()
      message(FATAL_ERROR "Unknown plugin format: ${format}")
    endif()
  elseif(WIN32)
    # Use user-level installation (LOCALAPPDATA) by default
    # System-level would be: $ENV{CommonProgramW6432}/VST3
    if(format STREQUAL "VST2")
      set(path "C:/Program Files/VSTPlugins")
    elseif(format STREQUAL "VST3")
      set(path "$ENV{LOCALAPPDATA}/Programs/Common/VST3")
    elseif(format STREQUAL "CLAP")
      set(path "$ENV{LOCALAPPDATA}/Programs/Common/CLAP")
    elseif(format STREQUAL "AU")
      # AudioUnit not supported on Windows
      set(path "")
    elseif(format STREQUAL "AAX")
      set(path "C:/Program Files/Common Files/Avid/Audio/Plug-Ins")
    elseif(format STREQUAL "MAX")
      set(path "")
    else()
      message(FATAL_ERROR "Unknown plugin format: ${format}")
    endif()
  elseif(UNIX)
    # Linux
    if(format STREQUAL "VST2")
      set(path "$ENV{HOME}/.vst")
    elseif(format STREQUAL "VST3")
      set(path "$ENV{HOME}/.vst3")
    elseif(format STREQUAL "CLAP")
      set(path "$ENV{HOME}/.clap")
    elseif(format STREQUAL "AU")
      # AudioUnit not supported on Linux
      set(path "")
    elseif(format STREQUAL "AAX")
      # AAX not supported on Linux
      set(path "")
    elseif(format STREQUAL "MAX")
      set(path "")
    else()
      message(FATAL_ERROR "Unknown plugin format: ${format}")
    endif()
  endif()

  set(${out_var} "${path}" PARENT_SCOPE)
endfunction()

#------------------------------------------------------------------------------
# Get the deployment path for a format (user override or default)
#------------------------------------------------------------------------------
function(mplug_get_deploy_path format out_var)
  # Check for user override first
  if(format STREQUAL "VST2" AND MPLUG_VST2_DEPLOY_PATH)
    set(${out_var} "${MPLUG_VST2_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  elseif(format STREQUAL "VST3" AND MPLUG_VST3_DEPLOY_PATH)
    set(${out_var} "${MPLUG_VST3_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  elseif(format STREQUAL "CLAP" AND MPLUG_CLAP_DEPLOY_PATH)
    set(${out_var} "${MPLUG_CLAP_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  elseif(format STREQUAL "AU" AND MPLUG_AU_DEPLOY_PATH)
    set(${out_var} "${MPLUG_AU_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  elseif(format STREQUAL "AAX" AND MPLUG_AAX_DEPLOY_PATH)
    set(${out_var} "${MPLUG_AAX_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  elseif(format STREQUAL "MAX" AND MPLUG_MAX_DEPLOY_PATH)
    set(${out_var} "${MPLUG_MAX_DEPLOY_PATH}" PARENT_SCOPE)
    return()
  endif()

  # Fall back to platform default
  mplug_get_default_deploy_path(${format} default_path)
  set(${out_var} "${default_path}" PARENT_SCOPE)
endfunction()

#------------------------------------------------------------------------------
# Internal: Create symlink to plugin
#------------------------------------------------------------------------------
function(_mplug_create_symlink target source_path dest_dir plugin_name)
  set(dest_path "${dest_dir}/${plugin_name}")

  if(WIN32)
    # Windows symlink (requires developer mode or admin)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMENT "[MPlug] Creating symlink: ${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E create_symlink "${source_path}" "${dest_path}"
    )
  else()
    # macOS/Linux symlink
    add_custom_command(TARGET ${target} POST_BUILD
      COMMENT "[MPlug] Creating symlink: ${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
      COMMAND rm -rf "${dest_path}"
      COMMAND ln -sfv "${source_path}" "${dest_path}"
    )
  endif()
endfunction()

#------------------------------------------------------------------------------
# Internal: Copy plugin to destination
#------------------------------------------------------------------------------
function(_mplug_copy_plugin target source_path dest_dir plugin_name is_bundle)
  set(dest_path "${dest_dir}/${plugin_name}")

  if(is_bundle)
    # Bundle (directory) copy
    add_custom_command(TARGET ${target} POST_BUILD
      COMMENT "[MPlug] Copying bundle: ${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E copy_directory "${source_path}" "${dest_path}"
    )
  else()
    # Single file copy
    add_custom_command(TARGET ${target} POST_BUILD
      COMMENT "[MPlug] Copying plugin: ${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${dest_dir}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${dest_path}"
      COMMAND ${CMAKE_COMMAND} -E copy "${source_path}" "${dest_path}"
    )
  endif()
endfunction()

#------------------------------------------------------------------------------
# Deploy a plugin to the system plugin folder
#
# Usage:
#   mplug_deploy_plugin(MyPluginVST3
#     FORMAT VST3
#     BUNDLE_PATH "${CMAKE_BINARY_DIR}/out/MyPlugin.vst3"
#     PLUGIN_NAME "MyPlugin.vst3"
#     IS_BUNDLE TRUE
#   )
#
# Arguments:
#   FORMAT      - Plugin format: VST3, CLAP, AU, AAX, or MAX
#   BUNDLE_PATH - Full path to the built plugin bundle/file
#   PLUGIN_NAME - Name of the plugin file/bundle (e.g., "MyPlugin.vst3")
#   IS_BUNDLE   - Optional override for whether the source path is a bundle directory
#------------------------------------------------------------------------------
function(mplug_deploy_plugin target)
  cmake_parse_arguments(DEPLOY
    ""
    "FORMAT;BUNDLE_PATH;PLUGIN_NAME;IS_BUNDLE"
    ""
    ${ARGN}
  )

  if(NOT DEPLOY_FORMAT)
    message(FATAL_ERROR "mplug_deploy_plugin: FORMAT is required")
  endif()

  if(NOT DEPLOY_BUNDLE_PATH)
    message(FATAL_ERROR "mplug_deploy_plugin: BUNDLE_PATH is required")
  endif()

  if(NOT DEPLOY_PLUGIN_NAME)
    message(FATAL_ERROR "mplug_deploy_plugin: PLUGIN_NAME is required")
  endif()

  # Skip if deployment is disabled
  if(NOT MPLUG_DEPLOY_PLUGINS)
    return()
  endif()

  # Get deployment path
  mplug_get_deploy_path(${DEPLOY_FORMAT} deploy_dir)

  if(NOT deploy_dir)
    message(WARNING "[MPlug] No deployment path for ${DEPLOY_FORMAT} on this platform")
    return()
  endif()

  # Determine if this is a bundle (directory) or single file.
  # Callers can override the default when deploying sidecar files such as Max help patchers.
  if(NOT "${DEPLOY_IS_BUNDLE}" STREQUAL "")
    set(is_bundle "${DEPLOY_IS_BUNDLE}")
  elseif(APPLE)
    set(is_bundle TRUE)
  elseif(DEPLOY_FORMAT STREQUAL "VST3" OR DEPLOY_FORMAT STREQUAL "AAX")
    set(is_bundle TRUE)
  else()
    set(is_bundle FALSE)
  endif()

  # Deploy using configured method
  if(MPLUG_DEPLOY_METHOD STREQUAL "SYMLINK")
    _mplug_create_symlink(${target}
      "${DEPLOY_BUNDLE_PATH}"
      "${deploy_dir}"
      "${DEPLOY_PLUGIN_NAME}"
    )
  else()
    _mplug_copy_plugin(${target}
      "${DEPLOY_BUNDLE_PATH}"
      "${deploy_dir}"
      "${DEPLOY_PLUGIN_NAME}"
      ${is_bundle}
    )
  endif()
endfunction()

#------------------------------------------------------------------------------
# Print deployment configuration (for debugging)
#------------------------------------------------------------------------------
function(mplug_print_deploy_config)
  message(STATUS "")
  message(STATUS "MPlug Deployment Configuration:")
  message(STATUS "  MPLUG_DEPLOY_PLUGINS: ${MPLUG_DEPLOY_PLUGINS}")
  message(STATUS "  MPLUG_DEPLOY_METHOD:  ${MPLUG_DEPLOY_METHOD}")

  if(MPLUG_DEPLOY_PLUGINS)
    mplug_get_deploy_path(VST3 vst3_path)
    mplug_get_deploy_path(CLAP clap_path)
    message(STATUS "  VST3 deploy path:     ${vst3_path}")
    message(STATUS "  CLAP deploy path:     ${clap_path}")
    if(MPLUG_VST2_SDK_DIR)
      mplug_get_deploy_path(VST2 vst2_path)
      message(STATUS "  VST2 deploy path:     ${vst2_path}")
    endif()
    if(APPLE)
      mplug_get_deploy_path(AU au_path)
      message(STATUS "  AU deploy path:       ${au_path}")
    endif()
    if(MPLUG_AAX_SDK_DIR)
      mplug_get_deploy_path(AAX aax_path)
      message(STATUS "  AAX deploy path:      ${aax_path}")
    endif()
    if(MPLUG_MAX_DEPLOY_PATH)
      mplug_get_deploy_path(MAX max_path)
      message(STATUS "  Max deploy path:      ${max_path}")
    endif()
  endif()
  message(STATUS "")
endfunction()
