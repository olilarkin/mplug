#!/bin/bash
# Pack an MCP App into an MCPB bundle for distribution.
#
# Usage: scripts/pack-mcpb.sh <PluginClass>
# Example: scripts/pack-mcpb.sh Chat303V2
#
# Prerequisites:
#   - Build the MCP App target first (cmake --build build/wasm --target MPlug<Class>McpApp)
#   - Install mcpb CLI: npm install -g @anthropic-ai/mcpb

set -euo pipefail

if [ $# -lt 1 ]; then
  echo "Usage: $0 <PluginClass>"
  echo "Example: $0 Chat303V2"
  exit 1
fi

PLUGIN_CLASS="$1"
APP_DIR="build/wasm/out/mcp_app/${PLUGIN_CLASS}.mcp-app"
OUTPUT_DIR="build/wasm/out/mcpb"

# Validate the app directory exists
if [ ! -d "$APP_DIR" ]; then
  echo "Error: MCP App directory not found: $APP_DIR"
  echo "Build it first: cmake --build build/wasm --target MPlug${PLUGIN_CLASS}McpApp"
  exit 1
fi

# Validate manifest.json exists
if [ ! -f "$APP_DIR/manifest.json" ]; then
  echo "Error: manifest.json not found in $APP_DIR"
  echo "Rebuild the MCP App target to generate it."
  exit 1
fi

# Check mcpb is available
if ! command -v mcpb &> /dev/null; then
  echo "Error: mcpb CLI not found."
  echo "Install it: npm install -g @anthropic-ai/mcpb"
  exit 1
fi

cd "$APP_DIR"

# Install dependencies if needed
if [ ! -d "node_modules" ]; then
  echo "Installing dependencies..."
  npm install
fi

# Build the app and server
echo "Building..."
npm run build

# Validate and pack
echo "Validating manifest..."
mcpb validate manifest.json

echo "Packing bundle..."
mcpb pack .

# Move .mcpb to output directory
cd - > /dev/null
mkdir -p "$OUTPUT_DIR"
mv "$APP_DIR"/*.mcpb "$OUTPUT_DIR/"

echo ""
echo "Bundle created in: $OUTPUT_DIR/"
ls "$OUTPUT_DIR"/*.mcpb
