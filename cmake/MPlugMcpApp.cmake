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
    ""
    "WCLAP_TARGET;PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;PLUGIN_NAME;DESCRIPTION"
    "FEATURES;INCLUDE_DIRS;COMPILE_DEFINITIONS"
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

  # Output directory for the MCP App bundle
  set(OUTPUT_DIR "${CMAKE_BINARY_DIR}/out/${MCP_APP_PLUGIN_CLASS}.mcp-app")

  # Generate a C++ program to extract parameter info at build time
  set(PARAM_GENERATOR_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_param_gen.cpp")
  set(PARAM_JSON_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_params.json")

  # Generate the parameter extraction source
  file(WRITE "${PARAM_GENERATOR_SOURCE}"
"// Auto-generated parameter extractor for ${MCP_APP_PLUGIN_CLASS}
#include \"${MCP_APP_PLUGIN_HEADER}\"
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
    printf(\"    \\\"isHidden\\\": %s\\n\", info.isHidden() ? \"true\" : \"false\");
    printf(\"  }\");
  }
  printf(\"\\n]\\n\");
  return 0;
}
")

  # Build the parameter generator as a native executable
  # We need to use the host compiler, not Emscripten
  set(PARAM_GENERATOR_EXE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_param_gen")

  # Find the native C++ compiler
  if(CMAKE_HOST_APPLE)
    find_program(NATIVE_CXX_COMPILER clang++ PATHS /usr/bin /usr/local/bin)
  elseif(CMAKE_HOST_UNIX)
    find_program(NATIVE_CXX_COMPILER g++ clang++ PATHS /usr/bin /usr/local/bin)
  else()
    find_program(NATIVE_CXX_COMPILER cl PATHS "C:/Program Files/Microsoft Visual Studio")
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

  # Custom command to generate the MCP App bundle
  add_custom_command(
    OUTPUT "${OUTPUT_STAMP}"
    DEPENDS ${MCP_APP_WCLAP_TARGET} "${PARAM_JSON_FILE}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/app"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/server"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${OUTPUT_DIR}/dist"
    # Copy TypeScript sources
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MCP_APP_SOURCE_DIR}/app" "${OUTPUT_DIR}/app"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MCP_APP_SOURCE_DIR}/server" "${OUTPUT_DIR}/server"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/tsconfig.json" "${OUTPUT_DIR}/tsconfig.json"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/tsconfig.server.json" "${OUTPUT_DIR}/tsconfig.server.json"
    COMMAND ${CMAKE_COMMAND} -E copy "${MCP_APP_SOURCE_DIR}/vite.config.ts" "${OUTPUT_DIR}/vite.config.ts"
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
      -DPARAM_JSON_FILE="${PARAM_JSON_FILE}"
      -DWCLAP_FILE="${WCLAP_FILE}"
      -DOUTPUT_FILE="${OUTPUT_DIR}/app/plugin-config.js"
      -P "${CMAKE_SOURCE_DIR}/cmake/GenerateMcpAppConfig.cmake"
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
