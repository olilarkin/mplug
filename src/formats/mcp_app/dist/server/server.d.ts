/**
 * MCP Server for MPLUG Audio Plugins
 *
 * This server provides:
 * - Tools for controlling plugin parameters via LLM
 * - Resources for the bundled HTML/JS/WASM app
 *
 * The server is configured at build time with plugin metadata
 * embedded from the C++ plugin definitions.
 */
import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
export interface PluginParameter {
    id: number;
    name: string;
    shortName: string;
    minValue: number;
    maxValue: number;
    defaultValue: number;
    unit: string;
    isStepped: boolean;
    isHidden: boolean;
    menuItems: {
        label: string;
        value: number;
    }[] | null;
}
export interface PluginConfig {
    name: string;
    id: string;
    description: string;
    parameters: PluginParameter[];
    isInstrument: boolean;
}
/**
 * Creates a new MCP server instance with tools and resources registered.
 */
export declare function createServerAsync(): Promise<McpServer>;
/**
 * Creates a new MCP server instance (sync wrapper for compatibility)
 */
export declare function createServer(): McpServer;
