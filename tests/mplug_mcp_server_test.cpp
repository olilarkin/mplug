#include <catch2/catch_test_macros.hpp>
#include <choc/text/choc_JSON.h>
#include <mplug_mcp_server.h>

#include <sstream>

namespace
{

// Helper to capture stdout and process a single message
std::string processMessage(mplug::mcp::McpServer& server, const std::string& message)
{
  std::stringstream input(message + "\n");
  std::stringstream output;

  auto oldCin = std::cin.rdbuf(input.rdbuf());
  auto oldCout = std::cout.rdbuf(output.rdbuf());
  auto oldCerr = std::cerr.rdbuf(nullptr);  // Suppress stderr

  std::string line;
  if (std::getline(std::cin, line) && !line.empty())
  {
    // Manually call handleMessage through the public interface isn't possible,
    // so we need to simulate by reading/writing through streams
  }

  std::cin.rdbuf(oldCin);
  std::cout.rdbuf(oldCout);
  std::cerr.rdbuf(oldCerr);

  return output.str();
}

// Test helper that processes messages and returns responses
class McpTestHelper
{
public:
  McpTestHelper()
  {
    // Register a simple test tool
    mServer.registerTool(
        "test_tool",
        "A test tool",
        choc::json::create(
            "type", "object",
            "properties", choc::value::createObject("")),
        [](const choc::value::Value&) {
          return choc::json::create("status", "ok");
        });
  }

  std::vector<std::string> process(const std::vector<std::string>& messages)
  {
    std::string input;
    for (const auto& msg : messages)
    {
      input += msg + "\n";
    }

    std::stringstream inputStream(input);
    std::stringstream outputStream;
    std::stringstream nullStream;

    auto oldCin = std::cin.rdbuf(inputStream.rdbuf());
    auto oldCout = std::cout.rdbuf(outputStream.rdbuf());
    auto oldCerr = std::cerr.rdbuf(nullStream.rdbuf());

    mServer.run();

    std::cin.rdbuf(oldCin);
    std::cout.rdbuf(oldCout);
    std::cerr.rdbuf(oldCerr);

    std::vector<std::string> responses;
    std::string line;
    while (std::getline(outputStream, line))
    {
      if (!line.empty())
      {
        responses.push_back(line);
      }
    }

    return responses;
  }

private:
  mplug::mcp::McpServer mServer;
};

}  // namespace

TEST_CASE("MCP Server handles integer request IDs", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":42,"method":"initialize","params":{}})",
  });

  REQUIRE(responses.size() == 1);

  auto response = choc::json::parse(responses[0]);
  REQUIRE(response["id"].get<int>() == 42);
  REQUIRE(response.hasObjectMember("result"));
}

TEST_CASE("MCP Server handles string request IDs", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":"abc-123-def","method":"initialize","params":{}})",
  });

  REQUIRE(responses.size() == 1);

  auto response = choc::json::parse(responses[0]);
  REQUIRE(response["id"].toString() == "abc-123-def");
  REQUIRE(response.hasObjectMember("result"));
}

TEST_CASE("MCP Server does not respond to notifications", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","method":"notifications/initialized"})",
      R"({"jsonrpc":"2.0","id":1,"method":"ping"})",
  });

  // Should have 2 responses: initialize and ping, but NOT notifications/initialized
  REQUIRE(responses.size() == 2);

  auto initResponse = choc::json::parse(responses[0]);
  REQUIRE(initResponse["id"].get<int>() == 0);

  auto pingResponse = choc::json::parse(responses[1]);
  REQUIRE(pingResponse["id"].get<int>() == 1);
}

TEST_CASE("MCP Server handles notifications/cancelled", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":99}})",
      R"({"jsonrpc":"2.0","id":1,"method":"ping"})",
  });

  // Should have 2 responses, notification should be silently ignored
  REQUIRE(responses.size() == 2);
}

TEST_CASE("MCP Server returns error for unknown methods", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","id":1,"method":"unknown/method"})",
  });

  REQUIRE(responses.size() == 2);

  auto errorResponse = choc::json::parse(responses[1]);
  REQUIRE(errorResponse["id"].get<int>() == 1);
  REQUIRE(errorResponse.hasObjectMember("error"));
  REQUIRE(errorResponse["error"]["code"].get<int>() == -32601);  // Method not found
}

TEST_CASE("MCP Server tools/list returns registered tools", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","id":1,"method":"tools/list"})",
  });

  REQUIRE(responses.size() == 2);

  auto toolsResponse = choc::json::parse(responses[1]);
  REQUIRE(toolsResponse["id"].get<int>() == 1);
  REQUIRE(toolsResponse.hasObjectMember("result"));

  auto tools = toolsResponse["result"]["tools"];
  REQUIRE(tools.size() == 1);
  REQUIRE(tools[0]["name"].toString() == "test_tool");
}

TEST_CASE("MCP Server tools/call executes tool and returns result", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"test_tool","arguments":{}}})",
  });

  REQUIRE(responses.size() == 2);

  auto callResponse = choc::json::parse(responses[1]);
  REQUIRE(callResponse["id"].get<int>() == 1);
  REQUIRE(callResponse.hasObjectMember("result"));
  REQUIRE(callResponse["result"]["isError"].get<bool>() == false);

  auto content = callResponse["result"]["content"];
  REQUIRE(content.size() == 1);
  REQUIRE(content[0]["type"].toString() == "text");
}

TEST_CASE("MCP Server ping returns empty result", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{}})",
      R"({"jsonrpc":"2.0","id":1,"method":"ping"})",
  });

  REQUIRE(responses.size() == 2);

  auto pingResponse = choc::json::parse(responses[1]);
  REQUIRE(pingResponse["id"].get<int>() == 1);
  REQUIRE(pingResponse.hasObjectMember("result"));
}

TEST_CASE("MCP Server rejects invalid JSON-RPC version", "[mcp]")
{
  McpTestHelper helper;

  auto responses = helper.process({
      R"({"jsonrpc":"1.0","id":0,"method":"initialize","params":{}})",
  });

  REQUIRE(responses.size() == 1);

  auto errorResponse = choc::json::parse(responses[0]);
  REQUIRE(errorResponse.hasObjectMember("error"));
}
