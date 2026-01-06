#pragma once

#include <choc/containers/choc_Value.h>
#include <choc/text/choc_JSON.h>

#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace mplug::mcp
{

// MCP protocol version
static constexpr const char* kProtocolVersion = "2024-11-05";

// JSON-RPC 2.0 error codes
static constexpr int kParseError = -32700;
static constexpr int kInvalidRequest = -32600;
static constexpr int kMethodNotFound = -32601;
static constexpr int kInvalidParams = -32602;
static constexpr int kInternalError = -32603;

struct Tool
{
  std::string name;
  std::string description;
  choc::value::Value inputSchema;
  std::function<choc::value::Value(const choc::value::Value&)> handler;
};

class McpServer
{
public:
  using ToolHandler = std::function<choc::value::Value(const choc::value::Value& args)>;

  void registerTool(const std::string& name,
                    const std::string& description,
                    choc::value::Value inputSchema,
                    ToolHandler handler)
  {
    mTools[name] = Tool{name, description, std::move(inputSchema), std::move(handler)};
  }

  void setExecutablePath(const std::string& path) { mExecutablePath = path; }

  // Main loop - reads from stdin, writes to stdout
  int run()
  {
    // Print connection instructions to stderr (doesn't interfere with JSON-RPC on stdout)
    std::cerr << "MCP server ready. Waiting for JSON-RPC messages on stdin...\n\n";

    std::cerr << "To use with Claude Code, add to ~/.claude.json:\n";
    std::cerr << "  \"mcpServers\": {\n";
    std::cerr << "    \"mplug\": { \"command\": \"" << mExecutablePath << "\", \"args\": [\"--mcp\"] }\n";
    std::cerr << "  }\n\n";

    std::cerr << "To use with Claude Desktop, add to:\n";
    std::cerr << "  macOS: ~/Library/Application Support/Claude/claude_desktop_config.json\n";
    std::cerr << "  Windows: %APPDATA%\\Claude\\claude_desktop_config.json\n\n";
    std::cerr << "  \"mcpServers\": {\n";
    std::cerr << "    \"mplug\": { \"command\": \"" << mExecutablePath << "\", \"args\": [\"--mcp\"] }\n";
    std::cerr << "  }\n\n";

    std::cerr << "Press Ctrl+C to exit.\n\n";

    std::string line;

    while (std::getline(std::cin, line))
    {
      if (line.empty())
      {
        continue;
      }

      try
      {
        handleMessage(line);
      }
      catch (const std::exception& e)
      {
        sendError(-1, kInternalError, std::string("Internal error: ") + e.what());
      }
    }

    return 0;
  }

private:
  void handleMessage(const std::string& line)
  {
    choc::value::Value request;

    try
    {
      request = choc::json::parse(line);
    }
    catch (const choc::json::ParseError& e)
    {
      sendError(-1, kParseError, std::string("Parse error: ") + e.what());
      return;
    }

    // Get request ID (may be null for notifications)
    int requestId = -1;
    if (request.hasObjectMember("id"))
    {
      auto idValue = request["id"];
      if (idValue.isInt())
      {
        requestId = idValue.get<int>();
      }
    }

    // Check for jsonrpc version
    if (!request.hasObjectMember("jsonrpc") || request["jsonrpc"].toString() != "2.0")
    {
      sendError(requestId, kInvalidRequest, "Invalid JSON-RPC version");
      return;
    }

    // Get method
    if (!request.hasObjectMember("method"))
    {
      sendError(requestId, kInvalidRequest, "Missing method");
      return;
    }

    std::string method = request["method"].toString();

    // Handle different methods
    if (method == "initialize")
    {
      handleInitialize(request, requestId);
    }
    else if (method == "initialized")
    {
      // Notification - no response needed
    }
    else if (method == "tools/list")
    {
      handleToolsList(requestId);
    }
    else if (method == "tools/call")
    {
      handleToolsCall(request, requestId);
    }
    else if (method == "ping")
    {
      handlePing(requestId);
    }
    else if (method == "notifications/cancelled")
    {
      // Ignore cancellation notifications
    }
    else
    {
      sendError(requestId, kMethodNotFound, "Method not found: " + method);
    }
  }

  void handleInitialize(const choc::value::Value& request, int requestId)
  {
    (void)request;  // Could validate client info/capabilities

    // Build capabilities response
    auto capabilities = choc::json::create(
        "tools", choc::json::create("listChanged", false));

    auto serverInfo = choc::json::create(
        "name", "MPlug CLI",
        "version", "1.0.0");

    auto result = choc::json::create(
        "protocolVersion", kProtocolVersion,
        "capabilities", capabilities,
        "serverInfo", serverInfo);

    sendResult(requestId, result);
    mInitialized = true;
  }

  void handleToolsList(int requestId)
  {
    auto toolsArray = choc::value::createEmptyArray();

    for (const auto& [name, tool] : mTools)
    {
      auto toolObj = choc::json::create(
          "name", tool.name,
          "description", tool.description,
          "inputSchema", tool.inputSchema);

      toolsArray.addArrayElement(toolObj);
    }

    auto result = choc::json::create("tools", toolsArray);
    sendResult(requestId, result);
  }

  void handleToolsCall(const choc::value::Value& request, int requestId)
  {
    if (!request.hasObjectMember("params"))
    {
      sendError(requestId, kInvalidParams, "Missing params");
      return;
    }

    auto params = request["params"];

    if (!params.hasObjectMember("name"))
    {
      sendError(requestId, kInvalidParams, "Missing tool name");
      return;
    }

    std::string toolName = params["name"].toString();

    auto it = mTools.find(toolName);
    if (it == mTools.end())
    {
      sendError(requestId, kInvalidParams, "Unknown tool: " + toolName);
      return;
    }

    // Get arguments (may be empty object)
    choc::value::Value args;
    if (params.hasObjectMember("arguments"))
    {
      args = params["arguments"];
    }
    else
    {
      args = choc::value::createObject("");
    }

    try
    {
      // Call the tool handler
      auto toolResult = it->second.handler(args);

      // Format as MCP tool result with content array
      auto contentItem = choc::json::create(
          "type", "text",
          "text", choc::json::toString(toolResult, false));

      auto contentArray = choc::value::createEmptyArray();
      contentArray.addArrayElement(contentItem);

      auto result = choc::json::create(
          "content", contentArray,
          "isError", false);

      sendResult(requestId, result);
    }
    catch (const std::exception& e)
    {
      // Tool execution error - return as isError: true
      auto contentItem = choc::json::create(
          "type", "text",
          "text", std::string("Error: ") + e.what());

      auto contentArray = choc::value::createEmptyArray();
      contentArray.addArrayElement(contentItem);

      auto result = choc::json::create(
          "content", contentArray,
          "isError", true);

      sendResult(requestId, result);
    }
  }

  void handlePing(int requestId)
  {
    sendResult(requestId, choc::value::createObject(""));
  }

  void sendResult(int requestId, const choc::value::Value& result)
  {
    auto response = choc::json::create(
        "jsonrpc", "2.0",
        "id", requestId,
        "result", result);

    sendResponse(response);
  }

  void sendError(int requestId, int code, const std::string& message)
  {
    auto error = choc::json::create(
        "code", code,
        "message", message);

    choc::value::Value response;
    if (requestId >= 0)
    {
      response = choc::json::create(
          "jsonrpc", "2.0",
          "id", requestId,
          "error", error);
    }
    else
    {
      // No valid ID - use null
      response = choc::json::create(
          "jsonrpc", "2.0",
          "error", error);
      response.addMember("id", choc::value::Value());
    }

    sendResponse(response);
  }

  void sendResponse(const choc::value::Value& response)
  {
    // Output as single line (no embedded newlines) followed by newline
    std::cout << choc::json::toString(response, false) << "\n";
    std::cout.flush();
  }

  std::map<std::string, Tool> mTools;
  std::string mExecutablePath;
  bool mInitialized = false;
};

}  // namespace mplug::mcp
