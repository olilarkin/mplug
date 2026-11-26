# MPlugMcpApp.cmake
# CMake module for creating MCP App bundles from WCLAP plugins
#
# This module generates a complete MCP App package that includes:
# - A Node.js MCP server for LLM integration
# - A bundled HTML/JS app with embedded WASM plugin
# - Parameter schemas generated from plugin metadata
#
# The build output is a directory that can be built with npm:
#   cd build/out/PluginName.mcp-app && npm install && npm run build

# Path to the MCP App TypeScript source
set(MCP_APP_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/formats/mcp_app")

function(mplug_add_mcp_app target_name)
  cmake_parse_arguments(MCP_APP
    "TRIGGER_MODE"
    "WCLAP_TARGET;PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;PLUGIN_NAME;DESCRIPTION;CUSTOM_UI_DIR;VERSION;VENDOR;ICON"
    "FEATURES;INCLUDE_DIRS;COMPILE_DEFINITIONS;TRIGGER_PADS"
    ${ARGN}
  )

  if(NOT MCP_APP_WCLAP_TARGET)
    message(FATAL_ERROR "mplug_add_mcp_app: WCLAP_TARGET is required")
  endif()

  if(NOT MCP_APP_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_mcp_app: PLUGIN_CLASS is required")
  endif()

  if(NOT MCP_APP_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_mcp_app: PLUGIN_HEADER is required")
  endif()

  if(NOT MCP_APP_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_mcp_app: PLUGIN_ID is required")
  endif()

  if(NOT MCP_APP_PLUGIN_NAME)
    set(MCP_APP_PLUGIN_NAME "${MCP_APP_PLUGIN_CLASS}")
  endif()

  if(NOT MCP_APP_DESCRIPTION)
    set(MCP_APP_DESCRIPTION "")
  endif()

  if(NOT MCP_APP_VERSION)
    set(MCP_APP_VERSION "1.0.0")
  endif()

  if(NOT MCP_APP_VENDOR)
    set(MCP_APP_VENDOR "MPlug")
  endif()

  # Determine if this is an instrument (based on features)
  set(IS_INSTRUMENT "false")
  if(MCP_APP_FEATURES)
    foreach(feature ${MCP_APP_FEATURES})
      if(feature STREQUAL "instrument" OR feature STREQUAL "synthesizer")
        set(IS_INSTRUMENT "true")
        break()
      endif()
    endforeach()
  endif()

  # Check if trigger mode is enabled (single button instead of keyboard)
  set(IS_TRIGGER_MODE "false")
  if(MCP_APP_TRIGGER_MODE)
    set(IS_TRIGGER_MODE "true")
  endif()

  # Convert TRIGGER_PADS to JSON array
  # Format: "Label:note" or "Label:note:color"
  set(TRIGGER_PADS_JSON "[]")
  if(MCP_APP_TRIGGER_PADS)
    set(PADS_LIST "")
    foreach(pad ${MCP_APP_TRIGGER_PADS})
      # Parse "Label:note" or "Label:note:color"
      string(REPLACE ":" ";" pad_parts "${pad}")
      list(LENGTH pad_parts pad_parts_len)
      list(GET pad_parts 0 pad_label)
      list(GET pad_parts 1 pad_note)
      if(pad_parts_len GREATER 2)
        list(GET pad_parts 2 pad_color)
      else()
        set(pad_color "")
      endif()
      if(PADS_LIST)
        set(PADS_LIST "${PADS_LIST},")
      endif()
      # Use escaped quotes for JSON strings
      if(pad_color)
        set(PADS_LIST "${PADS_LIST}{\\\"label\\\":\\\"${pad_label}\\\",\\\"note\\\":${pad_note},\\\"color\\\":\\\"${pad_color}\\\"}")
      else()
        set(PADS_LIST "${PADS_LIST}{\\\"label\\\":\\\"${pad_label}\\\",\\\"note\\\":${pad_note}}")
      endif()
    endforeach()
    set(TRIGGER_PADS_JSON "[${PADS_LIST}]")
  endif()

  # Output directory for the MCP App bundle
  set(OUTPUT_DIR "${CMAKE_BINARY_DIR}/out/mcp_app/${MCP_APP_PLUGIN_CLASS}.mcp-app")

  # Generate a C++ program to extract parameter info at build time
  set(PARAM_GENERATOR_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_param_gen.cpp")
  set(PARAM_JSON_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_params.json")

  # Generate the parameter extraction source
  file(WRITE "${PARAM_GENERATOR_SOURCE}"
"// Auto-generated parameter extractor for ${MCP_APP_PLUGIN_CLASS}
#include \"${MCP_APP_PLUGIN_HEADER}\"
#include <mplug/mplug_parameter_format.h>
#include <cstdio>

const char* unitToString(mplug::ParameterUnit unit)
{
  switch (unit)
  {
    case mplug::ParameterUnit::Decibels: return \"dB\";
    case mplug::ParameterUnit::Percent: return \"%\";
    case mplug::ParameterUnit::Hertz: return \"Hz\";
    case mplug::ParameterUnit::Milliseconds: return \"ms\";
    case mplug::ParameterUnit::Seconds: return \"s\";
    case mplug::ParameterUnit::Semitones: return \"st\";
    case mplug::ParameterUnit::Cents: return \"ct\";
    case mplug::ParameterUnit::Octaves: return \"oct\";
    case mplug::ParameterUnit::Pan: return \"pan\";
    case mplug::ParameterUnit::Ratio: return \"ratio\";
    default: return \"\";
  }
}

int main()
{
  printf(\"[\\n\");
  for (std::size_t i = 0; i < ${MCP_APP_PLUGIN_CLASS}::parameterCount(); ++i)
  {
    auto info = ${MCP_APP_PLUGIN_CLASS}::parameterInfo(i);
    if (i > 0) printf(\",\\n\");
    printf(\"  {\\n\");
    printf(\"    \\\"id\\\": %zu,\\n\", i);
    printf(\"    \\\"name\\\": \\\"%.*s\\\",\\n\", static_cast<int>(info.name.size()), info.name.data());
    printf(\"    \\\"shortName\\\": \\\"%.*s\\\",\\n\", static_cast<int>(info.shortName.size()), info.shortName.data());
    printf(\"    \\\"minValue\\\": %g,\\n\", info.minValue);
    printf(\"    \\\"maxValue\\\": %g,\\n\", info.maxValue);
    printf(\"    \\\"defaultValue\\\": %g,\\n\", info.defaultValue);
    printf(\"    \\\"unit\\\": \\\"%s\\\",\\n\", unitToString(info.unit));
    printf(\"    \\\"isStepped\\\": %s,\\n\", info.isStepped() ? \"true\" : \"false\");
    printf(\"    \\\"isHidden\\\": %s,\\n\", info.isHidden() ? \"true\" : \"false\");
    // Display rules shared with mplug::formatParameterValue() so the web UI matches host readouts
    printf(\"    \\\"display\\\": {\\\"precision\\\": %d, \\\"suffix\\\": \\\"%s\\\", \\\"separator\\\": \\\"%s\\\", \\\"pan\\\": %s, \\\"hertz\\\": %s},\\n\",
           mplug::displayPrecision(info), mplug::getUnitSuffix(info.unit), mplug::getUnitSeparator(info.unit),
           info.unit == mplug::ParameterUnit::Pan ? \"true\" : \"false\", info.unit == mplug::ParameterUnit::Hertz ? \"true\" : \"false\");
    // Output menu items for enum parameters
    if (info.hasValueStrings())
    {
      printf(\"    \\\"menuItems\\\": [\\n\");
      for (std::size_t j = 0; j < info.valueStringCount; ++j)
      {
        if (j > 0) printf(\",\\n\");
        printf(\"      {\\\"label\\\": \\\"%.*s\\\", \\\"value\\\": %zu}\",
               static_cast<int>(info.valueStrings[j].size()), info.valueStrings[j].data(), j);
      }
      printf(\"\\n    ]\\n\");
    }
    else
    {
      printf(\"    \\\"menuItems\\\": null\\n\");
    }
    printf(\"  }\");
  }
  printf(\"\\n]\\n\");
  return 0;
}
")

  # Build the parameter generator as a native executable
  # We need to use the host compiler, not Emscripten
  set(PARAM_GENERATOR_EXE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_param_gen")
  if(CMAKE_HOST_WIN32)
    string(APPEND PARAM_GENERATOR_EXE ".exe")
  endif()

  # Find the native C++ compiler
  if(CMAKE_HOST_APPLE)
    find_program(NATIVE_CXX_COMPILER clang++ PATHS /usr/bin /usr/local/bin)
  elseif(CMAKE_HOST_UNIX)
    find_program(NATIVE_CXX_COMPILER g++ clang++ PATHS /usr/bin /usr/local/bin)
  else()
    # The command below uses GCC-style flags, so a GNU-style driver is needed (not cl.exe)
    find_program(NATIVE_CXX_COMPILER clang++ g++ PATHS "$ENV{ProgramFiles}/LLVM/bin")
  endif()

  if(NOT NATIVE_CXX_COMPILER)
    set(NATIVE_CXX_COMPILER "c++")
  endif()

  # Build include directory arguments
  set(INCLUDE_ARGS
    -I${CMAKE_SOURCE_DIR}/include
    -I${CMAKE_SOURCE_DIR}/modules/choc
    -I${CMAKE_CURRENT_SOURCE_DIR}
    -I${CMAKE_CURRENT_BINARY_DIR}
  )
  foreach(inc_dir ${MCP_APP_INCLUDE_DIRS})
    list(APPEND INCLUDE_ARGS -I${inc_dir})
  endforeach()

  # Build compile definition arguments
  set(DEFINE_ARGS "")
  foreach(def ${MCP_APP_COMPILE_DEFINITIONS})
    list(APPEND DEFINE_ARGS -D${def})
  endforeach()

  add_custom_command(
    OUTPUT "${PARAM_JSON_FILE}"
    COMMAND ${NATIVE_CXX_COMPILER}
      -std=c++20
      ${INCLUDE_ARGS}
      ${DEFINE_ARGS}
      "${PARAM_GENERATOR_SOURCE}"
      -o "${PARAM_GENERATOR_EXE}"
    COMMAND "${PARAM_GENERATOR_EXE}" > "${PARAM_JSON_FILE}"
    DEPENDS "${PARAM_GENERATOR_SOURCE}" "${MCP_APP_PLUGIN_HEADER}"
    COMMENT "Extracting parameter info for ${MCP_APP_PLUGIN_CLASS}"
  )

  # Get the WCLAP output path
  get_target_property(WCLAP_OUTPUT_DIR ${MCP_APP_WCLAP_TARGET} RUNTIME_OUTPUT_DIRECTORY)
  set(WCLAP_FILE "${WCLAP_OUTPUT_DIR}/module.wasm")

  # Create the output directory stamp file
  set(OUTPUT_STAMP "${CMAKE_CURRENT_BINARY_DIR}/${target_name}.stamp")

  # Build list of copy commands for custom command
  # Always copy: server, config files, base module, wclap-host.ts, wclap-processor.ts
  set(COPY_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/app"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/app/base"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/server"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/dist"
    # Always copy server and config files
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MCP_APP_SOURCE_DIR}/server" "${OUTPUT_DIR}/server"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/tsconfig.json" "${OUTPUT_DIR}/tsconfig.json"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/tsconfig.server.json" "${OUTPUT_DIR}/tsconfig.server.json"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/vite.config.ts" "${OUTPUT_DIR}/vite.config.ts"
    # Always copy base module and WCLAP host files
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MCP_APP_SOURCE_DIR}/app/base" "${OUTPUT_DIR}/app/base"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/app/wclap-host.ts" "${OUTPUT_DIR}/app/wclap-host.ts"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/app/wclap-processor.ts" "${OUTPUT_DIR}/app/wclap-processor.ts"
  )

  # Copy UI files: either from CUSTOM_UI_DIR or default
  if(MCP_APP_CUSTOM_UI_DIR)
    # Custom UI: copy from plugin's ui directory
    set(CUSTOM_UI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/${MCP_APP_CUSTOM_UI_DIR}")
    list(APPEND COPY_COMMANDS
      COMMAND ${CMAKE_COMMAND} -E copy "${CUSTOM_UI_PATH}/mcp-app.html" "${OUTPUT_DIR}/app/mcp-app.html"
      COMMAND ${CMAKE_COMMAND} -E copy "${CUSTOM_UI_PATH}/mcp-app.ts" "${OUTPUT_DIR}/app/mcp-app.ts"
    )
    # Copy any additional TS files from custom UI directory (like drum-grid.ts)
    file(GLOB CUSTOM_UI_EXTRA_FILES "${CUSTOM_UI_PATH}/*.ts")
    foreach(extra_file ${CUSTOM_UI_EXTRA_FILES})
      get_filename_component(extra_filename ${extra_file} NAME)
      if(NOT extra_filename STREQUAL "mcp-app.ts")
        list(APPEND COPY_COMMANDS
          COMMAND ${CMAKE_COMMAND} -E copy "${extra_file}" "${OUTPUT_DIR}/app/${extra_filename}"
        )
      endif()
    endforeach()
    # Copy tool-schema.json if it exists (for custom tool fields)
    if(EXISTS "${CUSTOM_UI_PATH}/tool-schema.json")
      list(APPEND COPY_COMMANDS
        COMMAND ${CMAKE_COMMAND} -E copy "${CUSTOM_UI_PATH}/tool-schema.json" "${OUTPUT_DIR}/dist/tool-schema.json"
      )
      message(STATUS "MCP App ${target_name}: Found custom tool schema")
    endif()
    message(STATUS "MCP App ${target_name}: Using custom UI from ${MCP_APP_CUSTOM_UI_DIR}")
  else()
    # Default UI: copy from MCP_APP_SOURCE_DIR/app
    list(APPEND COPY_COMMANDS
      COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/app/mcp-app.html" "${OUTPUT_DIR}/app/mcp-app.html"
      COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/app/mcp-app.ts" "${OUTPUT_DIR}/app/mcp-app.ts"
    )
  endif()

  # Copy icon: use custom ICON if provided, otherwise default from MCP_APP_SOURCE_DIR
  if(MCP_APP_ICON)
    set(ICON_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/${MCP_APP_ICON}")
    message(STATUS "MCP App ${target_name}: Using custom icon from ${MCP_APP_ICON}")
  else()
    set(ICON_SOURCE "${MCP_APP_SOURCE_DIR}/icon.png")
  endif()
  list(APPEND COPY_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E copy "${ICON_SOURCE}" "${OUTPUT_DIR}/icon.png"
  )

  # Custom command to generate the MCP App bundle
  add_custom_command(
    OUTPUT "${OUTPUT_STAMP}"
    DEPENDS ${MCP_APP_WCLAP_TARGET} "${PARAM_JSON_FILE}"
    ${COPY_COMMANDS}
    # Generate plugin-specific package.json
    COMMAND ${CMAKE_COMMAND}
      -DPLUGIN_NAME="${MCP_APP_PLUGIN_NAME}"
      -DPLUGIN_ID="${MCP_APP_PLUGIN_ID}"
      -DTEMPLATE_FILE="${MCP_APP_SOURCE_DIR}/package.json"
      -DOUTPUT_FILE="${OUTPUT_DIR}/package.json"
      -P "${CMAKE_SOURCE_DIR}/cmake/GenerateMcpAppPackage.cmake"
    # Generate plugin configuration
    COMMAND ${CMAKE_COMMAND}
      -DPLUGIN_NAME="${MCP_APP_PLUGIN_NAME}"
      -DPLUGIN_ID="${MCP_APP_PLUGIN_ID}"
      -DPLUGIN_DESCRIPTION="${MCP_APP_DESCRIPTION}"
      -DIS_INSTRUMENT="${IS_INSTRUMENT}"
      -DIS_TRIGGER_MODE="${IS_TRIGGER_MODE}"
      -DTRIGGER_PADS_JSON="${TRIGGER_PADS_JSON}"
      -DPARAM_JSON_FILE="${PARAM_JSON_FILE}"
      -DWCLAP_FILE="${WCLAP_FILE}"
      -DOUTPUT_FILE="${OUTPUT_DIR}/app/plugin-config.js"
      -P "${CMAKE_SOURCE_DIR}/cmake/GenerateMcpAppConfig.cmake"
    # Generate MCPB bundle manifest
    COMMAND ${CMAKE_COMMAND}
      -DPLUGIN_NAME="${MCP_APP_PLUGIN_NAME}"
      -DPLUGIN_ID="${MCP_APP_PLUGIN_ID}"
      -DPLUGIN_DESCRIPTION="${MCP_APP_DESCRIPTION}"
      -DVERSION="${MCP_APP_VERSION}"
      -DVENDOR="${MCP_APP_VENDOR}"
      -DOUTPUT_DIR="${OUTPUT_DIR}"
      -P "${CMAKE_SOURCE_DIR}/cmake/GenerateMcpBundleManifest.cmake"
    # Create stamp file
    COMMAND ${CMAKE_COMMAND} -E touch "${OUTPUT_STAMP}"
    COMMENT "Generating MCP App bundle for ${MCP_APP_PLUGIN_CLASS}"
  )

  # Add custom target
  add_custom_target(${target_name} ALL DEPENDS "${OUTPUT_STAMP}")

  # Add a convenience message
  add_custom_command(TARGET ${target_name} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "MCP App generated at: ${OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "To build: cd ${OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E echo "         npm install"
    COMMAND ${CMAKE_COMMAND} -E echo "         npm run build"
  )

endfunction()
