# MPlugWam.cmake
# CMake module for creating WAM (Web Audio Modules) plugin targets

# WAM requires Emscripten
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "MPlugWam requires Emscripten. Use: emcmake cmake ...")
endif()

# Helper function to escape strings for JavaScript
function(_mplug_wam_escape_js_string input output_var)
  string(REPLACE "\\" "\\\\" escaped "${input}")
  string(REPLACE "'" "\\'" escaped "${escaped}")
  string(REPLACE "\"" "\\\"" escaped "${escaped}")
  set(${output_var} "${escaped}" PARENT_SCOPE)
endfunction()

function(mplug_add_wam target_name)
  cmake_parse_arguments(WAM
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;PLUGIN_ID;VENDOR;URL;VERSION;DESCRIPTION"
    "SOURCES;KEYWORDS"
    ${ARGN}
  )

  if(NOT WAM_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_wam: PLUGIN_CLASS is required")
  endif()

  if(NOT WAM_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_wam: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  if(NOT WAM_PLUGIN_ID)
    message(FATAL_ERROR "mplug_add_wam: PLUGIN_ID is required (e.g., com.mplug.gain)")
  endif()

  if(NOT WAM_VENDOR)
    set(WAM_VENDOR "MPlug")
  endif()

  if(NOT WAM_URL)
    set(WAM_URL "")
  endif()

  if(NOT WAM_VERSION)
    set(WAM_VERSION "1.0.0")
  endif()

  if(NOT WAM_DESCRIPTION)
    set(WAM_DESCRIPTION "")
  endif()

  # Output directory for WAM bundle
  set(WAM_OUTPUT_DIR "${CMAKE_BINARY_DIR}/out/${WAM_PLUGIN_CLASS}.wam")

  # Generate the WAM entry point source file
  set(WAM_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_wam_entry.cpp")
  file(WRITE "${WAM_ENTRY_FILE}"
"// Auto-generated WAM entry point for ${WAM_PLUGIN_CLASS}
#include \"${WAM_PLUGIN_HEADER}\"
#include \"mplug_wam_factory.h\"

MPLUG_WAM(${WAM_PLUGIN_CLASS})
")

  # CRITICAL: WASM targets must be executables, not libraries
  add_executable(${target_name} ${WAM_SOURCES} ${WAM_ENTRY_FILE})

  target_compile_features(${target_name} PRIVATE cxx_std_20)

  # Emscripten compile options
  target_compile_options(${target_name} PRIVATE
    -msimd128           # Enable SIMD
    -fno-exceptions     # No C++ exceptions (smaller code)
    $<$<CONFIG:Debug>:-g>  # DWARF debug info for debug builds
  )

  # Emscripten link options for WAM
  # We use MODULARIZE and EXPORT_ES6 for proper ESM module support
  target_link_options(${target_name} PRIVATE
    -msimd128
    -sSTANDALONE_WASM                           # Pure WASM, minimal runtime
    --no-entry                                  # No main function
    "-sEXPORTED_FUNCTIONS=['_wam_create','_wam_destroy','_wam_prepare','_wam_reset','_wam_process','_wam_get_parameter_count','_wam_get_parameter_value','_wam_set_parameter_value','_wam_get_parameter_name','_wam_get_parameter_min','_wam_get_parameter_max','_wam_get_parameter_default','_wam_get_plugin_name','_wam_get_plugin_id','_wam_get_vendor','_wam_get_version','_wam_get_input_channel_count','_wam_get_output_channel_count','_wam_is_instrument','_wam_processes_midi','_malloc','_free']"
    -sINITIAL_MEMORY=1mb                        # Initial heap size
    -sALLOW_MEMORY_GROWTH=1                     # Allow heap to grow
    -sMAXIMUM_MEMORY=64mb                       # Maximum heap size
    --export=memory                             # Export memory for audio buffer access
    $<$<CONFIG:Debug>:-g>                       # DWARF debug info for debug builds
  )

  # Output as module.wasm in the WAM bundle directory
  set_target_properties(${target_name} PROPERTIES
    OUTPUT_NAME "module"
    SUFFIX ".wasm"
    RUNTIME_OUTPUT_DIRECTORY "${WAM_OUTPUT_DIR}"
  )

  # Include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/wam
  )

  # Link CHOC (header-only)
  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Define metadata as preprocessor macros
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_WAM=1
      MPLUG_WAM_ID="${WAM_PLUGIN_ID}"
      MPLUG_WAM_NAME="${WAM_PLUGIN_CLASS}"
      MPLUG_WAM_VENDOR="${WAM_VENDOR}"
      MPLUG_WAM_URL="${WAM_URL}"
      MPLUG_WAM_VERSION="${WAM_VERSION}"
  )

  # Generate JavaScript files from templates
  # We need to query the plugin class at configure time to get metadata
  # Since we can't run the plugin, we'll generate placeholders and let the
  # JavaScript files be templates that get filled in at build time

  # Create a helper script to generate the JavaScript files
  # The script will be run as a post-build command

  # For now, create static templates with placeholders
  # These will be populated by a custom command

  # Escape strings for JavaScript
  _mplug_wam_escape_js_string("${WAM_PLUGIN_CLASS}" WAM_NAME_ESCAPED)
  _mplug_wam_escape_js_string("${WAM_VENDOR}" WAM_VENDOR_ESCAPED)
  _mplug_wam_escape_js_string("${WAM_VERSION}" WAM_VERSION_ESCAPED)
  _mplug_wam_escape_js_string("${WAM_DESCRIPTION}" WAM_DESCRIPTION_ESCAPED)
  _mplug_wam_escape_js_string("${WAM_URL}" WAM_URL_ESCAPED)

  # Build keywords array for JavaScript
  set(KEYWORDS_JS "")
  if(WAM_KEYWORDS)
    foreach(keyword ${WAM_KEYWORDS})
      _mplug_wam_escape_js_string("${keyword}" keyword_escaped)
      if(KEYWORDS_JS)
        string(APPEND KEYWORDS_JS ", ")
      endif()
      string(APPEND KEYWORDS_JS "'${keyword_escaped}'")
    endforeach()
  endif()

  # Create processor name (lowercase, no spaces)
  string(TOLOWER "${WAM_PLUGIN_CLASS}" WAM_PROCESSOR_NAME_LOWER)
  string(REPLACE " " "-" WAM_PROCESSOR_NAME "${WAM_PROCESSOR_NAME_LOWER}")

  # Set template variables
  set(MPLUG_WAM_NAME "${WAM_NAME_ESCAPED}")
  set(MPLUG_WAM_VENDOR "${WAM_VENDOR_ESCAPED}")
  set(MPLUG_WAM_VERSION "${WAM_VERSION_ESCAPED}")
  set(MPLUG_WAM_DESCRIPTION "${WAM_DESCRIPTION_ESCAPED}")
  set(MPLUG_WAM_URL "${WAM_URL_ESCAPED}")
  set(MPLUG_WAM_KEYWORDS "${KEYWORDS_JS}")
  set(MPLUG_WAM_PROCESSOR_NAME "${WAM_PROCESSOR_NAME}")
  set(MPLUG_WAM_PROCESSOR_CLASS "${WAM_PLUGIN_CLASS}")
  set(MPLUG_WAM_CLASS_NAME "${WAM_PLUGIN_CLASS}WAM")
  set(MPLUG_WAM_OUTPUT_DIR "${WAM_PLUGIN_CLASS}.wam")

  # Default I/O configuration (will be updated by generate script)
  # These are compile-time placeholders - real values come from the C++ code
  set(MPLUG_WAM_INPUT_CHANNELS "2")
  set(MPLUG_WAM_OUTPUT_CHANNELS "2")
  set(MPLUG_WAM_PARAMETER_COUNT "1")
  set(MPLUG_WAM_INPUT_BUS_COUNT "1")
  set(MPLUG_WAM_OUTPUT_BUS_COUNT "1")
  set(MPLUG_WAM_OUTPUT_CHANNEL_COUNTS "2")
  set(MPLUG_WAM_IS_INSTRUMENT "false")
  set(MPLUG_WAM_HAS_AUDIO_INPUT "true")
  set(MPLUG_WAM_HAS_AUDIO_OUTPUT "true")
  set(MPLUG_WAM_HAS_MIDI_INPUT "false")

  # Default parameter info (empty array - real values come from C++)
  set(MPLUG_WAM_PARAMETER_INFO "[]")

  # Configure processor.js from template
  configure_file(
    "${MPLUG_SOURCE_DIR}/src/formats/wam/templates/processor.js.in"
    "${WAM_OUTPUT_DIR}/processor.js"
    @ONLY
  )

  # Configure index.js from template
  configure_file(
    "${MPLUG_SOURCE_DIR}/src/formats/wam/templates/index.js.in"
    "${WAM_OUTPUT_DIR}/index.js"
    @ONLY
  )

  # Generate descriptor.json
  file(WRITE "${WAM_OUTPUT_DIR}/descriptor.json"
"{
  \"name\": \"${WAM_NAME_ESCAPED}\",
  \"vendor\": \"${WAM_VENDOR_ESCAPED}\",
  \"version\": \"${WAM_VERSION_ESCAPED}\",
  \"apiVersion\": \"2.0.0\",
  \"description\": \"${WAM_DESCRIPTION_ESCAPED}\",
  \"keywords\": [${KEYWORDS_JS}],
  \"isInstrument\": false,
  \"website\": \"${WAM_URL_ESCAPED}\",
  \"thumbnail\": \"\",
  \"hasAudioInput\": true,
  \"hasAudioOutput\": true,
  \"hasMidiInput\": false,
  \"hasMidiOutput\": false
}
")

  # Configure demo.html from template
  configure_file(
    "${MPLUG_SOURCE_DIR}/src/formats/wam/templates/demo.html.in"
    "${WAM_OUTPUT_DIR}/demo.html"
    @ONLY
  )

endfunction()
