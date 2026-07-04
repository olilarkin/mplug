# MPlugWClap.cmake
# CMake module for creating WCLAP (WebAssembly CLAP) plugin targets

# WCLAP requires Emscripten
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "MPlugWClap requires Emscripten. Use: emcmake cmake ...")
endif()

function(mplug_add_wclap target_name)
  cmake_parse_arguments(WCLAP
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;BUNDLE_NAME;VENDOR;URL;VERSION;DESCRIPTION"
    "SOURCES;FEATURES"
    ${ARGN}
  )

  # Artifact/bundle file name (free-form, e.g. "my-plug"); the C++ class keeps
  # naming code-level identifiers (factory functions, entry points).
  if(NOT WCLAP_BUNDLE_NAME)
    set(WCLAP_BUNDLE_NAME "${WCLAP_PLUGIN_CLASS}")
  endif()

  if(NOT WCLAP_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_wclap: PLUGIN_CLASS is required")
  endif()

  if(NOT WCLAP_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_wclap: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT WCLAP_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_wclap: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT WCLAP_VENDOR)
    set(WCLAP_VENDOR "MPlug")
  endif()

  if(NOT WCLAP_URL)
    set(WCLAP_URL "")
  endif()

  if(NOT WCLAP_VERSION)
    set(WCLAP_VERSION "1.0.0")
  endif()

  if(NOT WCLAP_DESCRIPTION)
    set(WCLAP_DESCRIPTION "")
  endif()

  # Build features string for the macro
  set(FEATURES_STRING "")
  if(WCLAP_FEATURES)
    foreach(feature ${WCLAP_FEATURES})
      string(APPEND FEATURES_STRING "\"${feature}\", ")
    endforeach()
  else()
    string(APPEND FEATURES_STRING "\"audio-effect\", ")
  endif()

  # Generate the WCLAP entry point source file
  set(WCLAP_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_wclap_entry.cpp")
  file(WRITE "${WCLAP_ENTRY_FILE}"
"// Auto-generated WCLAP entry point for ${WCLAP_PLUGIN_CLASS}
#include \"${WCLAP_PLUGIN_HEADER}\"
#include \"mplug_wclap_factory.h\"

MPLUG_WCLAP(${WCLAP_PLUGIN_CLASS})
")

  # CRITICAL: WASM targets must be executables, not libraries
  add_executable(${target_name} ${WCLAP_SOURCES} ${WCLAP_ENTRY_FILE})

  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Emscripten compile options
  target_compile_options(${target_name} PRIVATE
    -msimd128           # Enable SIMD
    --no-entry          # No main function
    -fno-exceptions     # No C++ exceptions (smaller code)
    $<$<CONFIG:Debug>:-g>                       # DWARF debug info for debug builds
  )

  # Emscripten link options for WCLAP
  target_link_options(${target_name} PRIVATE
    -msimd128
    -sSTANDALONE_WASM                           # Pure WASM, no JavaScript glue
    --no-entry                                  # No main function
    "-sEXPORTED_FUNCTIONS=['_clap_entry','_malloc']"  # Export entry point and malloc
    -sINITIAL_MEMORY=512kb                      # Initial heap size
    -sALLOW_MEMORY_GROWTH=1                     # Allow heap to grow
    -sALLOW_TABLE_GROWTH=1                      # Allow function table to grow
    -sPURE_WASI                                 # Target WASI interface
    --export-table                              # Export function table
    $<$<CONFIG:Debug>:-g>                       # DWARF debug info for debug builds
  )

  # Output as .wclap/module.wasm
  set_target_properties(${target_name} PROPERTIES
    OUTPUT_NAME "module"
    SUFFIX ".wasm"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/${WCLAP_BUNDLE_NAME}.wclap"
  )

  # Include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/wclap
      ${MPLUG_SOURCE_DIR}/modules/clap/include
  )

  # Link CHOC (header-only)
  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Define metadata as preprocessor macros
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_WCLAP=1
      MPLUG_WCLAP_ID="${WCLAP_PLUGIN_ID}"
      MPLUG_WCLAP_NAME="${WCLAP_PLUGIN_CLASS}"
      MPLUG_WCLAP_VENDOR="${WCLAP_VENDOR}"
      MPLUG_WCLAP_URL="${WCLAP_URL}"
      MPLUG_WCLAP_VERSION="${WCLAP_VERSION}"
      MPLUG_WCLAP_DESCRIPTION="${WCLAP_DESCRIPTION}"
      MPLUG_WCLAP_FEATURES=${FEATURES_STRING}
  )

endfunction()
