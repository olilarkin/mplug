# GenerateMcpBundleManifest.cmake
# Generates manifest.json and .mcpbignore for MCPB bundle packaging
#
# Input variables:
#   PLUGIN_NAME       - Display name (e.g. "Chat303 V2")
#   PLUGIN_ID         - Plugin identifier (e.g. "com.mplug.chat303v2")
#   PLUGIN_DESCRIPTION - One-line description
#   VERSION           - Semantic version (e.g. "1.0.0")
#   VENDOR            - Author name (e.g. "MPlug")
#   OUTPUT_DIR        - Directory to write manifest.json and .mcpbignore

# Clean up CMake escape backslashes from spaces
string(REPLACE "\\ " " " PLUGIN_NAME_CLEAN "${PLUGIN_NAME}")
string(REPLACE "\\ " " " PLUGIN_DESCRIPTION_CLEAN "${PLUGIN_DESCRIPTION}")

# Escape double quotes for JSON
string(REPLACE "\"" "\\\"" PLUGIN_NAME_ESCAPED "${PLUGIN_NAME_CLEAN}")
string(REPLACE "\"" "\\\"" PLUGIN_DESCRIPTION_ESCAPED "${PLUGIN_DESCRIPTION_CLEAN}")

# Derive tool name: strip "MPlug " prefix, lowercase, replace spaces with hyphens
# This replicates the logic in server.ts
string(REGEX REPLACE "^MPlug " "" TOOL_NAME "${PLUGIN_NAME_CLEAN}")
string(TOLOWER "${TOOL_NAME}" TOOL_NAME)
string(REGEX REPLACE "[ ]+" "-" TOOL_NAME "${TOOL_NAME}")

# Derive package name from plugin ID: dots to hyphens, lowercase
string(REPLACE "." "-" PACKAGE_NAME "${PLUGIN_ID}")
string(TOLOWER "${PACKAGE_NAME}" PACKAGE_NAME)

# Build a short description for the manifest.
# The full DESCRIPTION may contain a PERSONALITY prompt for the MCP server —
# strip everything from "PERSONALITY:" onward for the bundle manifest.
if(PLUGIN_DESCRIPTION_CLEAN)
  string(FIND "${PLUGIN_DESCRIPTION_CLEAN}" "PERSONALITY:" PERSONALITY_POS)
  if(PERSONALITY_POS GREATER -1)
    string(SUBSTRING "${PLUGIN_DESCRIPTION_CLEAN}" 0 ${PERSONALITY_POS} SHORT_DESCRIPTION)
    string(STRIP "${SHORT_DESCRIPTION}" SHORT_DESCRIPTION)
  else()
    set(SHORT_DESCRIPTION "${PLUGIN_DESCRIPTION_CLEAN}")
  endif()
  string(REPLACE "\"" "\\\"" MANIFEST_DESCRIPTION "${SHORT_DESCRIPTION}")
else()
  set(MANIFEST_DESCRIPTION "Control the ${PLUGIN_NAME_ESCAPED} audio plugin.")
endif()

# Generate manifest.json
file(WRITE "${OUTPUT_DIR}/manifest.json"
"{
  \"manifest_version\": \"0.2\",
  \"name\": \"@mplug/${PACKAGE_NAME}\",
  \"display_name\": \"${PLUGIN_NAME_ESCAPED}\",
  \"version\": \"${VERSION}\",
  \"description\": \"${MANIFEST_DESCRIPTION}\",
  \"icon\": \"icon.png\",
  \"author\": { \"name\": \"${VENDOR}\" },
  \"server\": {
    \"type\": \"node\",
    \"entry_point\": \"dist/index.js\",
    \"mcp_config\": {
      \"command\": \"node\",
      \"args\": [\"\${__dirname}/dist/index.js\", \"--stdio\"]
    }
  },
  \"tools\": [
    {
      \"name\": \"${TOOL_NAME}\",
      \"description\": \"${MANIFEST_DESCRIPTION}\"
    }
  ],
  \"tools_generated\": false
}
")

# Generate .mcpbignore
file(WRITE "${OUTPUT_DIR}/.mcpbignore"
"node_modules/
/app/
/server/
*.ts
tsconfig.json
tsconfig.server.json
vite.config.ts
*.mcpb
")

message(STATUS "Generated manifest.json and .mcpbignore: ${OUTPUT_DIR}")
