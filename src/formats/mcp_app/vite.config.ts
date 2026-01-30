import { defineConfig, type Plugin } from "vite";
import { viteSingleFile } from "vite-plugin-singlefile";
import { build } from "esbuild";
import * as path from "path";

const INPUT = process.env.INPUT;
if (!INPUT) {
  throw new Error("INPUT environment variable is not set");
}

const isDevelopment = process.env.NODE_ENV === "development";

/**
 * Vite plugin that compiles the AudioWorklet processor and provides it as an inline string.
 * This is necessary because MCP app iframes can't fetch external files.
 */
function inlineWorkletProcessor(): Plugin {
  const virtualModuleId = "virtual:wclap-processor";
  const resolvedVirtualModuleId = "\0" + virtualModuleId;

  return {
    name: "inline-worklet-processor",
    resolveId(id) {
      if (id === virtualModuleId) {
        return resolvedVirtualModuleId;
      }
    },
    async load(id) {
      if (id === resolvedVirtualModuleId) {
        // Compile the processor TypeScript to JavaScript
        const processorPath = path.resolve(
          import.meta.dirname,
          "app/wclap-processor.ts"
        );

        const result = await build({
          entryPoints: [processorPath],
          bundle: true,
          write: false,
          format: "iife",
          target: "es2020",
          minify: !isDevelopment,
        });

        const code = result.outputFiles[0].text;

        // Export as a string constant
        return `export const processorCode = ${JSON.stringify(code)};`;
      }
    },
  };
}

export default defineConfig({
  plugins: [inlineWorkletProcessor(), viteSingleFile()],
  build: {
    sourcemap: isDevelopment ? "inline" : undefined,
    cssMinify: !isDevelopment,
    minify: !isDevelopment,
    rollupOptions: {
      input: INPUT,
    },
    outDir: "dist",
    emptyOutDir: false,
  },
});
