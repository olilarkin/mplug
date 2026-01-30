# GenerateMcpAppConfig.cmake
# Generates configuration files with embedded plugin data

# Read the parameter JSON
file(READ "${PARAM_JSON_FILE}" PARAM_JSON)

# Read and base64 encode the WASM file
execute_process(
  COMMAND base64 -i "${WCLAP_FILE}"
  OUTPUT_VARIABLE WASM_BASE64
  OUTPUT_STRIP_TRAILING_WHITESPACE
)

# Remove newlines from base64 output
string(REPLACE "\n" "" WASM_BASE64 "${WASM_BASE64}")

# Remove CMake's escape backslashes from spaces
string(REPLACE "\\ " " " PLUGIN_NAME_CLEAN "${PLUGIN_NAME}")
string(REPLACE "\\ " " " PLUGIN_DESCRIPTION_CLEAN "${PLUGIN_DESCRIPTION}")

# Escape double quotes for JSON
string(REPLACE "\"" "\\\"" PLUGIN_NAME_ESCAPED "${PLUGIN_NAME_CLEAN}")
string(REPLACE "\"" "\\\"" PLUGIN_DESCRIPTION_ESCAPED "${PLUGIN_DESCRIPTION_CLEAN}")

# Get the directory path and derive the JSON config path
get_filename_component(OUTPUT_DIR "${OUTPUT_FILE}" DIRECTORY)

# Write the JSON configuration for the server
file(WRITE "${OUTPUT_DIR}/../dist/plugin-config.json"
"{
  \"name\": \"${PLUGIN_NAME_ESCAPED}\",
  \"id\": \"${PLUGIN_ID}\",
  \"description\": \"${PLUGIN_DESCRIPTION_ESCAPED}\",
  \"isInstrument\": ${IS_INSTRUMENT},
  \"parameters\": ${PARAM_JSON}
}
")

# Write the JavaScript configuration for the app (embedded in HTML)
file(WRITE "${OUTPUT_FILE}"
"// Auto-generated plugin configuration
window.PLUGIN_WASM_BASE64 = \"${WASM_BASE64}\";
window.PLUGIN_NAME = \"${PLUGIN_NAME_ESCAPED}\";
window.PLUGIN_ID = \"${PLUGIN_ID}\";
")

message(STATUS "Generated plugin configs: ${OUTPUT_FILE}")
