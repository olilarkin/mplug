# MPlugMax.cmake
# CMake module for creating Max/MSP externals using Cycling '74 min-api

include(FetchContent)
include(MPlugDeploy)

option(MAX_SDK_CODESIGN_EXTERNS "Sign macos externs during build" ON)
set(MAX_SDK_CODESIGN_IDENTITY "" CACHE STRING
    "Code signing identity used for Max externals on macOS; empty falls back to ad-hoc signing")

set(MPLUG_MIN_API_DIR "" CACHE PATH "Path to a local Cycling '74 min-api checkout")
set(MPLUG_MIN_API_GIT_REPOSITORY "https://github.com/Cycling74/min-api.git" CACHE STRING
    "Git repository used to fetch Cycling '74 min-api when MPLUG_BUILD_MAX is enabled")
set(MPLUG_MIN_API_GIT_TAG "main" CACHE STRING
    "Git tag, branch, or commit used to fetch Cycling '74 min-api")

function(_mplug_require_min_api)
  if(TARGET mplug_min_api_ready)
    return()
  endif()

  if(MPLUG_MIN_API_DIR)
    set(_mplug_min_api_root "${MPLUG_MIN_API_DIR}")
  else()
    FetchContent_Declare(
      mplug_min_api
      GIT_REPOSITORY "${MPLUG_MIN_API_GIT_REPOSITORY}"
      GIT_TAG "${MPLUG_MIN_API_GIT_TAG}"
      GIT_SHALLOW TRUE
      GIT_PROGRESS TRUE
      GIT_SUBMODULES_RECURSE TRUE
    )
    FetchContent_GetProperties(mplug_min_api)
    if(NOT mplug_min_api_POPULATED)
      if(POLICY CMP0169)
        cmake_policy(PUSH)
        cmake_policy(SET CMP0169 OLD)
      endif()
      FetchContent_Populate(mplug_min_api)
      if(POLICY CMP0169)
        cmake_policy(POP)
      endif()
    endif()
    set(_mplug_min_api_root "${mplug_min_api_SOURCE_DIR}")
  endif()

  if(NOT EXISTS "${_mplug_min_api_root}/script/min-pretarget.cmake")
    message(FATAL_ERROR
      "min-api was not found at ${_mplug_min_api_root}. "
      "Set MPLUG_MIN_API_DIR to a valid checkout or enable network access so FetchContent can download it.")
  endif()

  set(C74_MIN_API_DIR "${_mplug_min_api_root}" CACHE INTERNAL "Cycling '74 min-api root")
  set(C74_MAX_SDK_DIR "${C74_MIN_API_DIR}/max-sdk-base" CACHE INTERNAL "Cycling '74 Max SDK root")
  set(C74_SUPPORT_DIR "${C74_MAX_SDK_DIR}/c74support" CACHE INTERNAL "Cycling '74 Max SDK support dir")
  set(MAX_SDK_INCLUDES "${C74_SUPPORT_DIR}/max-includes" CACHE INTERNAL "Cycling '74 Max SDK includes")
  set(MAX_SDK_MSP_INCLUDES "${C74_SUPPORT_DIR}/msp-includes" CACHE INTERNAL "Cycling '74 MSP includes")
  set(MAX_SDK_JIT_INCLUDES "${C74_SUPPORT_DIR}/jit-includes" CACHE INTERNAL "Cycling '74 Jitter includes")
  set(C74_INCLUDES
    "${MAX_SDK_INCLUDES}"
    "${MAX_SDK_MSP_INCLUDES}"
    "${MAX_SDK_JIT_INCLUDES}"
    "${MAX_SDK_INCLUDES}/.."
    "${C74_MIN_API_DIR}/include"
  )
  set(MaxAPI_LIB "${MAX_SDK_INCLUDES}/x64/MaxAPI.lib" CACHE INTERNAL "Cycling '74 Max API import library")
  set(MaxAudio_LIB "${MAX_SDK_MSP_INCLUDES}/x64/MaxAudio.lib" CACHE INTERNAL "Cycling '74 Max Audio import library")
  set(Jitter_LIB "${MAX_SDK_JIT_INCLUDES}/x64/jitlib.lib" CACHE INTERNAL "Cycling '74 Jitter import library")

  add_library(mplug_min_api_ready INTERFACE)
  target_include_directories(mplug_min_api_ready INTERFACE
    ${C74_INCLUDES}
  )
  target_compile_definitions(mplug_min_api_ready INTERFACE C74_MIN_API)
endfunction()

function(_mplug_max_make_class_identifier input_name out_var)
  string(REPLACE "~" "_tilde" _value "${input_name}")
  string(REGEX REPLACE "[^A-Za-z0-9]+" "_" _value "${_value}")
  string(REGEX REPLACE "_+" "_" _value "${_value}")
  string(REGEX REPLACE "^_" "" _value "${_value}")
  string(REGEX REPLACE "_$" "" _value "${_value}")
  if(_value MATCHES "^[0-9]")
    set(_value "mplug_${_value}")
  endif()
  set(${out_var} "${_value}" PARENT_SCOPE)
endfunction()

function(_mplug_default_max_name plugin_id out_var)
  string(REPLACE "." ";" _parts "${plugin_id}")
  list(LENGTH _parts _part_count)
  if(_part_count GREATER 1)
    list(REMOVE_AT _parts 0)
    string(REPLACE ";" "." _name "${_parts}")
  else()
    set(_name "${plugin_id}")
  endif()

  if(NOT _name MATCHES "~$")
    string(APPEND _name "~")
  endif()

  set(${out_var} "${_name}" PARENT_SCOPE)
endfunction()

function(mplug_add_max target_name)
  if(NOT MPLUG_BUILD_MAX)
    return()
  endif()

  if(NOT APPLE AND NOT WIN32)
    message(STATUS "Skipping ${target_name}: Max/MSP externals are only supported on macOS and Windows")
    return()
  endif()

  _mplug_require_min_api()

  cmake_parse_arguments(MAX
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;OBJECT_NAME;VERSION"
    "SOURCES"
    ${ARGN}
  )

  if(NOT MAX_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_max: PLUGIN_CLASS is required")
  endif()

  if(NOT MAX_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_max: PLUGIN_HEADER is required")
  endif()

  if(NOT MAX_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_max: PLUGIN_ID is required")
  endif()

  if(NOT MAX_OBJECT_NAME)
    _mplug_default_max_name("${MAX_PLUGIN_ID}" MAX_OBJECT_NAME)
  endif()

  if(NOT MAX_VERSION)
    if(PROJECT_VERSION)
      set(MAX_VERSION "${PROJECT_VERSION}")
    else()
      set(MAX_VERSION "1.0.0")
    endif()
  endif()

  _mplug_max_make_class_identifier("${MAX_OBJECT_NAME}" MAX_CLASS_IDENTIFIER)

  set(MAX_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_max_entry.cpp")
  file(WRITE "${MAX_ENTRY_FILE}"
"// Auto-generated Max/MSP entry point for ${MAX_PLUGIN_CLASS}
#include \"${MAX_PLUGIN_HEADER}\"
#include \"mplug_max_adapter.h\"

MPLUG_MAX_EXTERNAL_NAMED(${MAX_CLASS_IDENTIFIER}, ${MAX_PLUGIN_CLASS}, \"${MAX_OBJECT_NAME}\")
")

  file(TO_CMAKE_PATH "${MAX_PLUGIN_HEADER}" _mplug_max_plugin_header_include)
  set(MAX_HELP_GENERATOR_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_max_help_generator.cpp")
  file(WRITE "${MAX_HELP_GENERATOR_FILE}"
"// Auto-generated Max/MSP help patch generator for ${MAX_PLUGIN_CLASS}
#include \"${_mplug_max_plugin_header_include}\"
#include \"mplug_max_help_patcher.h\"

#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
  if (argc != 2)
  {
    std::cerr << \"usage: ${target_name}MaxHelpGenerator <output.maxhelp>\\n\";
    return 1;
  }

  std::ofstream output(argv[1], std::ios::binary | std::ios::trunc);
  if (!output)
  {
    std::cerr << \"failed to open output file: \" << argv[1] << \"\\n\";
    return 1;
  }

  ::mplug::max::writeHelpPatcherJson<${MAX_PLUGIN_CLASS}>(output, \"${MAX_OBJECT_NAME}\");

  if (!output)
  {
    std::cerr << \"failed to write output file: \" << argv[1] << \"\\n\";
    return 1;
  }

  return 0;
}
")

  add_library(${target_name} MODULE
    ${MAX_SOURCES}
    ${MAX_ENTRY_FILE}
  )

  target_compile_features(${target_name} PRIVATE cxx_std_20)

  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/max
  )

  target_link_libraries(${target_name}
    PRIVATE
      choc
      mplug_min_api_ready
  )

  target_compile_definitions(${target_name} PRIVATE
    MPLUG_BUILDING_MAX=1
  )

  if(CMAKE_CROSSCOMPILING AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
    set(_mplug_max_help_generator_target "")
    set(_mplug_max_help_output "")
    message(STATUS "Skipping autogenerated Max help patcher for ${target_name} while cross-compiling")
  else()
    set(_mplug_max_help_generator_target "${target_name}MaxHelpGenerator")
    add_executable(${_mplug_max_help_generator_target} EXCLUDE_FROM_ALL
      ${MAX_HELP_GENERATOR_FILE}
    )
    target_compile_features(${_mplug_max_help_generator_target} PRIVATE cxx_std_20)
    target_include_directories(${_mplug_max_help_generator_target}
      PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${MPLUG_SOURCE_DIR}/src/formats/max
    )
    target_link_libraries(${_mplug_max_help_generator_target}
      PRIVATE
        mplug::mplug
    )
    add_dependencies(${target_name} ${_mplug_max_help_generator_target})
  endif()

  if(APPLE)
    set(MPLUG_MAX_BUNDLE_IDENTIFIER "${MAX_PLUGIN_ID}")
    set(MPLUG_MAX_VERSION "${MAX_VERSION}")
    set(MPLUG_MAX_OBJECT_NAME "${MAX_OBJECT_NAME}")
    set(MPLUG_MAX_COPYRIGHT "")
    set(MPLUG_MAX_EXCLUDE_FROM_COLLECTIVES "no")
    set(_mplug_max_info_plist "${CMAKE_CURRENT_BINARY_DIR}/${target_name}-Info.plist")
    configure_file(
      "${MPLUG_SOURCE_DIR}/cmake/templates/Max-Info.plist.in"
      "${_mplug_max_info_plist}"
      @ONLY
    )

    file(STRINGS "${C74_MAX_SDK_DIR}/script/max-linker-flags.txt" _mplug_max_linker_flags_raw)
    separate_arguments(_mplug_max_linker_flags UNIX_COMMAND "${_mplug_max_linker_flags_raw}")
    target_link_options(${target_name} PRIVATE ${_mplug_max_linker_flags})

    find_library(_mplug_max_msp_library MaxAudioAPI
      REQUIRED
      PATHS "${MAX_SDK_MSP_INCLUDES}"
      NO_DEFAULT_PATH
      NO_CMAKE_FIND_ROOT_PATH
    )
    find_library(_mplug_max_jitter_library JitterAPI
      REQUIRED
      PATHS "${MAX_SDK_JIT_INCLUDES}"
      NO_DEFAULT_PATH
      NO_CMAKE_FIND_ROOT_PATH
    )
    target_link_libraries(${target_name}
      PRIVATE
        ${_mplug_max_msp_library}
        ${_mplug_max_jitter_library}
    )
  elseif(WIN32)
    target_link_libraries(${target_name}
      PRIVATE
        ${MaxAPI_LIB}
        ${MaxAudio_LIB}
        ${Jitter_LIB}
    )
  endif()

  set(_mplug_max_output_dir "${CMAKE_BINARY_DIR}/out/max")

  if(APPLE)
    set_target_properties(${target_name} PROPERTIES
      BUNDLE TRUE
      BUNDLE_EXTENSION "mxo"
      OUTPUT_NAME "${MAX_OBJECT_NAME}"
      LIBRARY_OUTPUT_DIRECTORY "${_mplug_max_output_dir}"
      MACOSX_BUNDLE_INFO_PLIST "${_mplug_max_info_plist}"
      MACOSX_BUNDLE_BUNDLE_VERSION "${MAX_VERSION}"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${MAX_VERSION}"
      XCODE_ATTRIBUTE_WRAPPER_EXTENSION "mxo"
      XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${MAX_PLUGIN_ID}"
      XCODE_ATTRIBUTE_GENERATE_PKGINFO_FILE "YES"
    )

    if(_mplug_max_help_generator_target)
      set(_mplug_max_help_output "$<TARGET_BUNDLE_DIR:${target_name}>/../${MAX_OBJECT_NAME}.maxhelp")
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND $<TARGET_FILE:${_mplug_max_help_generator_target}> "${_mplug_max_help_output}"
        COMMENT "Generating ${MAX_OBJECT_NAME}.maxhelp"
        VERBATIM
      )
    endif()

    set(_mplug_max_pkginfo "${C74_MAX_SDK_DIR}/script/PkgInfo")
    if(EXISTS "${_mplug_max_pkginfo}")
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
          "${_mplug_max_pkginfo}"
          "$<TARGET_BUNDLE_CONTENT_DIR:${target_name}>/PkgInfo"
        COMMENT "Copying PkgInfo into ${target_name}.mxo"
      )
    endif()

    if(MAX_SDK_CODESIGN_EXTERNS)
      if(NOT MAX_SDK_CODESIGN_IDENTITY)
        set(MAX_SDK_CODESIGN_IDENTITY "-")
      endif()
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND codesign -s "${MAX_SDK_CODESIGN_IDENTITY}" -f --deep "$<TARGET_BUNDLE_DIR:${target_name}>"
        VERBATIM
      )
    endif()
  else()
    set_target_properties(${target_name} PROPERTIES
      PREFIX ""
      SUFFIX ".mxe64"
      OUTPUT_NAME "${MAX_OBJECT_NAME}"
      LIBRARY_OUTPUT_DIRECTORY "${_mplug_max_output_dir}"
    )

    if(_mplug_max_help_generator_target)
      set(_mplug_max_help_output "$<TARGET_FILE_DIR:${target_name}>/${MAX_OBJECT_NAME}.maxhelp")
      add_custom_command(TARGET ${target_name} POST_BUILD
        COMMAND $<TARGET_FILE:${_mplug_max_help_generator_target}> "${_mplug_max_help_output}"
        COMMENT "Generating ${MAX_OBJECT_NAME}.maxhelp"
        VERBATIM
      )
    endif()
  endif()

  if(MPLUG_MAX_DEPLOY_PATH)
    if(APPLE)
      set(_mplug_max_bundle_path "$<TARGET_BUNDLE_DIR:${target_name}>")
      set(_mplug_max_plugin_name "${MAX_OBJECT_NAME}.mxo")
    else()
      set(_mplug_max_bundle_path "$<TARGET_FILE:${target_name}>")
      set(_mplug_max_plugin_name "${MAX_OBJECT_NAME}.mxe64")
    endif()

    mplug_deploy_plugin(${target_name}
      FORMAT MAX
      BUNDLE_PATH "${_mplug_max_bundle_path}"
      PLUGIN_NAME "${_mplug_max_plugin_name}"
    )

    if(_mplug_max_help_output)
      mplug_deploy_plugin(${target_name}
        FORMAT MAX
        BUNDLE_PATH "${_mplug_max_help_output}"
        PLUGIN_NAME "${MAX_OBJECT_NAME}.maxhelp"
        IS_BUNDLE FALSE
      )
    endif()
  endif()
endfunction()
