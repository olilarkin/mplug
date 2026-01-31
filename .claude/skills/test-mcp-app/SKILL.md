# Test MCP App

Build and test MCP App WCLAP targets without Claude Desktop.

## Build Workflow

```bash
# 1. Build WCLAP and MCP App targets
cmake --build build/wclap --target PluginNameMcpApp

# 2. Build npm package
cd build/wclap/out/PluginName.mcp-app
npm install  # first time only
npm run build
```

## Testing Options

### Option 1: Browser UI Testing (with local server)
AudioWorklet requires a secure context. Use a local server:
```bash
cd build/wclap/out/PluginName.mcp-app/dist/app
npx serve -p 8080
# Open http://localhost:8080/mcp-app.html
```
✓ Audio works  ✓ Keyboard works  ✓ Sliders work  ✗ Tool calls

### Option 2: MCP Inspector (Interactive)
Test MCP protocol with web UI:
```bash
npx @modelcontextprotocol/inspector node /absolute/path/to/PluginName.mcp-app/dist/index.js --stdio
```
Opens http://localhost:6274 with auth token in URL. Use Tools tab to list and run tools.

### Option 3: Chrome DevTools MCP (Automated)
Use Chrome DevTools MCP to automate Inspector testing:

1. Start Inspector (note the auth token):
   ```bash
   npx @modelcontextprotocol/inspector node /path/to/dist/index.js --stdio &
   ```

2. Launch dedicated Chrome for MCP testing:
   ```bash
   /Applications/Google\ Chrome.app/Contents/MacOS/Google\ Chrome \
     --remote-debugging-port=9222 \
     --user-data-dir=/tmp/chrome-mcp-testing \
     --no-first-run about:blank &
   ```

3. Use Chrome DevTools MCP tools:
   - `new_page` → navigate to `http://localhost:6274/?MCP_PROXY_AUTH_TOKEN=<token>`
   - `click` → Connect button
   - `click` → Tools tab
   - `click` → List Tools
   - `click` → tool name → Run Tool
   - `take_snapshot` / `take_screenshot` → verify results

### Option 4: Raw JSON-RPC (Scripted)
Test MCP protocol directly via stdio:
```bash
(echo '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"test","version":"1.0"}}}'; \
 sleep 0.3; \
 echo '{"jsonrpc":"2.0","method":"notifications/initialized"}'; \
 sleep 0.3; \
 echo '{"jsonrpc":"2.0","id":2,"method":"tools/list"}'; \
 sleep 0.5) | node /path/to/dist/index.js --stdio
```

## Quick Iteration

1. Edit source in `src/formats/mcp_app/app/` or `src/formats/mcp_app/server/`
2. Force rebuild: `rm build/wclap/examples/*/PluginMcpApp.stamp`
3. Rebuild: `cmake --build build/wclap --target PluginMcpApp`
4. Rebuild npm: `cd build/wclap/out/Plugin.mcp-app && npm run build`
5. Refresh browser or restart Inspector

## Common Issues

**Sliders not showing**: WASM `_initialize()` not called - check wclap-processor.ts
**Parameters not updating**: Check struct alignment in parameter events
**Audio not working**: AudioWorklet requires localhost or HTTPS - use `npx serve`
**Inspector timeout**: Use absolute paths and ensure `--stdio` flag is passed
