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

import {
  registerAppResource,
  registerAppTool,
  RESOURCE_MIME_TYPE,
} from "@modelcontextprotocol/ext-apps/server";
import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
import type {
  CallToolResult,
  ReadResourceResult,
} from "@modelcontextprotocol/sdk/types.js";
import fs from "node:fs/promises";
import path from "node:path";
import { z } from "zod";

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
  menuItems: { label: string; value: number }[] | null;
}

export interface PluginConfig {
  name: string;
  id: string;
  description: string;
  parameters: PluginParameter[];
  isInstrument: boolean;
}

// Resolve the dist directory (works both from source and compiled)
const DIST_DIR = import.meta.filename.endsWith(".ts")
  ? path.join(import.meta.dirname, "../dist")
  : import.meta.dirname;

// Load plugin configuration from file
async function loadPluginConfig(): Promise<PluginConfig> {
  const configPath = path.join(DIST_DIR, "plugin-config.json");
  try {
    const content = await fs.readFile(configPath, "utf-8");
    return JSON.parse(content) as PluginConfig;
  } catch {
    // Default configuration for development
    return {
      name: "MPlug Plugin",
      id: "com.mplug.plugin",
      description: "An audio plugin",
      parameters: [],
      isInstrument: false,
    };
  }
}

/**
 * Create a Zod schema for the plugin's parameters
 */
function createParameterSchema(
  parameters: PluginParameter[]
): z.ZodType<Record<string, number>> {
  const schemaFields: Record<string, z.ZodTypeAny> = {};

  for (const param of parameters) {
    if (param.isHidden) continue;

    // Create description with range and unit info
    let description = param.name;
    if (param.unit) {
      description += ` (${param.unit})`;
    }
    description += `. Range: ${param.minValue} to ${param.maxValue}, default: ${param.defaultValue}`;

    // Create the number schema with constraints
    let numSchema = z.number().min(param.minValue).max(param.maxValue);
    if (param.isStepped) {
      numSchema = numSchema.int();
    }

    // Make it optional with default
    schemaFields[param.name] = numSchema.optional().describe(description);
  }

  return z.object(schemaFields) as z.ZodType<Record<string, number>>;
}

/**
 * Creates a new MCP server instance with tools and resources registered.
 */
export async function createServerAsync(): Promise<McpServer> {
  const config = await loadPluginConfig();

  const server = new McpServer({
    name: config.name,
    version: "1.0.0",
  });

  // Resource URI for the plugin app
  const resourceUri = `ui://${config.id}/mcp-app.html`;

  // Generate a short tool name - strip common prefixes for cleaner display
  // "MPlug Drum Machine" → "drum-machine"
  const shortName = config.name.replace(/^MPlug\s+/i, "");
  const toolName = shortName.toLowerCase().replace(/\s+/g, "-");

  // Check if this is a drum machine (has note input and is an instrument)
  const isDrumMachine = config.isInstrument && config.name.toLowerCase().includes("drum");

  // Build the input schema - include sequencer fields for drum machines
  const schemaFields: Record<string, z.ZodTypeAny> = {};

  // Add plugin parameters
  for (const param of config.parameters) {
    if (param.isHidden) continue;

    let description = param.name;
    if (param.unit) {
      description += ` (${param.unit})`;
    }
    description += `. Range: ${param.minValue} to ${param.maxValue}, default: ${param.defaultValue}`;

    let numSchema = z.number().min(param.minValue).max(param.maxValue);
    if (param.isStepped) {
      numSchema = numSchema.int();
    }
    schemaFields[param.name] = numSchema.optional().describe(description);
  }

  // Add sequencer fields for drum machines
  if (isDrumMachine) {
    schemaFields.tempo = z.number().min(60).max(240).optional().describe("Tempo in BPM (60-240)");
    schemaFields.swing = z.number().min(0).max(100).optional().describe("Swing amount (0-100%)");
    schemaFields.playing = z.boolean().optional().describe("Start/stop the sequencer");
    schemaFields.kick = z.string().optional().describe("16-step pattern, 'x' for hit, '.' for rest. Example: 'x...x...x...x...'");
    schemaFields.snare = z.string().optional().describe("16-step pattern, 'x' for hit, '.' for rest. Example: '....x.......x...'");
    schemaFields.hihat = z.string().optional().describe("16-step pattern, 'x' for hit, '.' for rest. Example: 'x.x.x.x.x.x.x.x.'");
    schemaFields.tom = z.string().optional().describe("16-step pattern, 'x' for hit, '.' for rest");
  }

  const inputSchema = z.object(schemaFields);

  // Build description
  let toolDescription = config.description || `Control the ${config.name} audio plugin.`;
  if (isDrumMachine) {
    toolDescription += " Set patterns using 'x' for hits and '.' for rests (16 steps per pattern).";
  } else if (config.isInstrument) {
    toolDescription += " This is an instrument plugin - use the virtual keyboard in the UI to play notes.";
  } else {
    toolDescription += " This is an audio effect plugin - audio will be processed through it.";
  }

  // Register the single unified tool
  registerAppTool(
    server,
    toolName,
    {
      title: `Control ${config.name}`,
      description: toolDescription,
      inputSchema,
      _meta: { ui: { resourceUri } },
    },
    async (args): Promise<CallToolResult> => {
      const params = args as Record<string, unknown>;

      // Separate plugin parameters from sequencer settings
      const setParams: Record<string, number> = {};
      const seqSettings: Record<string, unknown> = {};

      for (const [key, value] of Object.entries(params)) {
        if (value === undefined) continue;

        // Check if it's a sequencer field
        if (["tempo", "swing", "playing", "kick", "snare", "hihat", "tom"].includes(key)) {
          seqSettings[key] = value;
        } else {
          // It's a plugin parameter
          const param = config.parameters.find((p) => p.name === key);
          if (param && typeof value === "number") {
            setParams[key] = value;
          }
        }
      }

      // Build response text
      let text = `${config.name} updated:\n`;

      // Report parameter changes
      for (const [name, value] of Object.entries(setParams)) {
        const param = config.parameters.find((p) => p.name === name);
        if (param) {
          text += `- ${name}: ${value}${param.unit ? ` ${param.unit}` : ""}\n`;
        }
      }

      // Report sequencer changes
      if (seqSettings.tempo !== undefined) {
        text += `- Tempo: ${seqSettings.tempo} BPM\n`;
      }
      if (seqSettings.swing !== undefined) {
        text += `- Swing: ${seqSettings.swing}%\n`;
      }
      if (seqSettings.playing !== undefined) {
        text += `- Playing: ${seqSettings.playing ? "started" : "stopped"}\n`;
      }
      if (seqSettings.kick !== undefined) {
        text += `- Kick: ${seqSettings.kick}\n`;
      }
      if (seqSettings.snare !== undefined) {
        text += `- Snare: ${seqSettings.snare}\n`;
      }
      if (seqSettings.hihat !== undefined) {
        text += `- HiHat: ${seqSettings.hihat}\n`;
      }
      if (seqSettings.tom !== undefined) {
        text += `- Tom: ${seqSettings.tom}\n`;
      }

      if (Object.keys(setParams).length === 0 && Object.keys(seqSettings).length === 0) {
        text = `${config.name} opened with default settings.`;
      }

      return {
        content: [{ type: "text", text }],
        structuredContent: {
          pluginName: config.name,
          parameters: setParams,
          ...seqSettings,
        },
      };
    }
  );

  // Register the resource for the bundled app HTML
  registerAppResource(
    server,
    resourceUri,
    resourceUri,
    { mimeType: RESOURCE_MIME_TYPE },
    async (): Promise<ReadResourceResult> => {
      const html = await fs.readFile(
        path.join(DIST_DIR, "app", "mcp-app.html"),
        "utf-8"
      );

      return {
        contents: [
          { uri: resourceUri, mimeType: RESOURCE_MIME_TYPE, text: html },
        ],
      };
    }
  );

  return server;
}

/**
 * Creates a new MCP server instance (sync wrapper for compatibility)
 */
export function createServer(): McpServer {
  // For synchronous contexts, create with default config
  // The async version should be preferred
  const server = new McpServer({
    name: "MPlug Plugin",
    version: "1.0.0",
  });
  return server;
}
