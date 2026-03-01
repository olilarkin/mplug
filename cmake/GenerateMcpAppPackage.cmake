# GenerateMcpAppPackage.cmake
# Generates a plugin-specific package.json

# Escape special characters
string(REPLACE "\\" "\\\\" PLUGIN_NAME_ESCAPED "${PLUGIN_NAME}")
string(REPLACE "\"" "\\\"" PLUGIN_NAME_ESCAPED "${PLUGIN_NAME_ESCAPED}")

# Create a sanitized package name from plugin ID
string(REPLACE "." "-" PACKAGE_NAME "${PLUGIN_ID}")
string(TOLOWER "${PACKAGE_NAME}" PACKAGE_NAME)

# Generate package.json content
file(WRITE "${OUTPUT_FILE}"
"{
  \"name\": \"@mplug/mcp-app-${PACKAGE_NAME}\",
  \"version\": \"1.0.0\",
  \"private\": true,
  \"type\": \"module\",
  \"description\": \"MCP App for ${PLUGIN_NAME_ESCAPED}\",
  \"main\": \"dist/server.js\",
  \"bin\": {
    \"mcp-server-${PACKAGE_NAME}\": \"dist/index.js\"
  },
  \"scripts\": {
    \"build\": \"npm run build:app && npm run build:server\",
    \"build:app\": \"cross-env INPUT=app/mcp-app.html vite build\",
    \"build:server\": \"bun build server/server.ts --outdir dist --target node && bun build server/main.ts --outfile dist/index.js --target node --external \\\"./server.js\\\" --banner \\\"#!/usr/bin/env node\\\"\",
    \"watch\": \"cross-env INPUT=app/mcp-app.html vite build --watch\",
    \"serve\": \"node dist/index.js\",
    \"serve:stdio\": \"node dist/index.js --stdio\",
    \"dev\": \"cross-env INPUT=app/mcp-app.html vite\",
    \"pack:mcpb\": \"mcpb validate manifest.json && mcpb pack .\"
  },
  \"dependencies\": {
    \"@modelcontextprotocol/ext-apps\": \"^1.0.0\",
    \"@modelcontextprotocol/sdk\": \"^1.24.0\",
    \"cors\": \"^2.8.5\",
    \"express\": \"^5.1.0\",
    \"zod\": \"^4.1.13\"
  },
  \"devDependencies\": {
    \"@types/cors\": \"^2.8.19\",
    \"@types/express\": \"^5.0.0\",
    \"@types/node\": \"22.10.0\",
    \"cross-env\": \"^10.1.0\",
    \"typescript\": \"^5.9.3\",
    \"vite\": \"^6.0.0\",
    \"vite-plugin-singlefile\": \"^2.3.0\"
  }
}
")

message(STATUS "Generated package.json: ${OUTPUT_FILE}")
