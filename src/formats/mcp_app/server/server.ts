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
    name: `MPlug ${config.name}`,
    version: "1.0.0",
  });

  // Resource URI for the plugin app
  const resourceUri = `ui://${config.id}/mcp-app.html`;

  // Build parameter schema for tool input
  const parameterSchema = createParameterSchema(config.parameters);

  // Create output schema
  const outputSchema = z.object({
    pluginName: z.string(),
    parameters: z.record(z.string(), z.number()),
  });

  // Generate a short tool name from the plugin name (e.g., "Faust Synth" → "faust-synth")
  const toolName = config.name.toLowerCase().replace(/\s+/g, "-");

  // Register the main tool for controlling the plugin
  registerAppTool(
    server,
    toolName,
    {
      title: `Control ${config.name}`,
      description: config.description ||
        `Control the ${config.name} audio plugin. ${
          config.isInstrument
            ? "This is an instrument plugin - use the virtual keyboard in the UI to play notes."
            : "This is an audio effect plugin - audio will be processed through it."
        }`,
      inputSchema: parameterSchema,
      outputSchema,
      _meta: { ui: { resourceUri } },
    },
    async (args): Promise<CallToolResult> => {
      // Return the parameters that were set
      const setParams: Record<string, number> = {};
      const params = args as Record<string, number>;

      for (const param of config.parameters) {
        if (param.isHidden) continue;
        if (params[param.name] !== undefined) {
          setParams[param.name] = params[param.name];
        }
      }

      // Build response text
      let text = `${config.name} parameters updated:\n`;
      for (const [name, value] of Object.entries(setParams)) {
        const param = config.parameters.find((p) => p.name === name);
        if (param) {
          text += `- ${name}: ${value}${param.unit ? ` ${param.unit}` : ""}\n`;
        }
      }

      if (Object.keys(setParams).length === 0) {
        text = `${config.name} opened with default parameters.`;
      }

      return {
        content: [{ type: "text", text }],
        structuredContent: {
          pluginName: config.name,
          parameters: setParams,
        },
      };
    }
  );

  // Register sequencer tool for drum machine
  // Only register if this is a drum machine (has note input and is an instrument)
  const isDrumMachine = config.isInstrument && config.name.toLowerCase().includes("drum");
  if (isDrumMachine) {
    const seqSchema = z.object({
      tempo: z
        .number()
        .min(60)
        .max(240)
        .optional()
        .describe("Tempo in BPM (60-240)"),
      swing: z
        .number()
        .min(0)
        .max(100)
        .optional()
        .describe("Swing amount (0-100%)"),
      playing: z.boolean().optional().describe("Start/stop the sequencer"),
      kick: z
        .string()
        .optional()
        .describe("16-step pattern, 'x' for hit, '.' for rest"),
      snare: z
        .string()
        .optional()
        .describe("16-step pattern, 'x' for hit, '.' for rest"),
      hihat: z
        .string()
        .optional()
        .describe("16-step pattern, 'x' for hit, '.' for rest"),
      tom: z
        .string()
        .optional()
        .describe("16-step pattern, 'x' for hit, '.' for rest"),
    });

    registerAppTool(
      server,
      `${toolName}-sequencer`,
      {
        title: `${config.name} Sequencer`,
        description: `Control the drum sequencer. Patterns use 'x' for hits and '.' for rests. Example: "x...x...x...x..." for a basic four-on-the-floor kick pattern.`,
        inputSchema: seqSchema,
        _meta: { ui: { resourceUri } },
      },
      async (args): Promise<CallToolResult> => {
        const params = args as {
          tempo?: number;
          swing?: number;
          playing?: boolean;
          kick?: string;
          snare?: string;
          hihat?: string;
          tom?: string;
        };

        // Build response text
        let text = `${config.name} sequencer updated:\n`;
        if (params.tempo !== undefined) {
          text += `- Tempo: ${params.tempo} BPM\n`;
        }
        if (params.swing !== undefined) {
          text += `- Swing: ${params.swing}%\n`;
        }
        if (params.playing !== undefined) {
          text += `- Playing: ${params.playing ? "started" : "stopped"}\n`;
        }
        if (params.kick !== undefined) {
          text += `- Kick: ${params.kick}\n`;
        }
        if (params.snare !== undefined) {
          text += `- Snare: ${params.snare}\n`;
        }
        if (params.hihat !== undefined) {
          text += `- HiHat: ${params.hihat}\n`;
        }
        if (params.tom !== undefined) {
          text += `- Tom: ${params.tom}\n`;
        }

        if (Object.keys(params).length === 0) {
          text = `${config.name} sequencer opened with current settings.`;
        }

        // Pass pattern strings directly - the client will parse them
        return {
          content: [{ type: "text", text }],
          structuredContent: {
            pluginName: config.name,
            ...params,  // Pass tempo, swing, playing, kick, snare, hihat, tom directly
          },
        };
      }
    );
  }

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
