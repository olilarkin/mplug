/// <reference types="vite/client" />

declare module "virtual:wclap-processor" {
  export const processorCode: string;
}

// AudioWorklet types for the processor
declare class AudioWorkletProcessor {
  readonly port: MessagePort;
  process(
    inputs: Float32Array[][],
    outputs: Float32Array[][],
    parameters: Record<string, Float32Array>
  ): boolean;
}

declare function registerProcessor(
  name: string,
  processorCtor: new (options?: AudioWorkletNodeOptions) => AudioWorkletProcessor
): void;

declare const currentFrame: number;
declare const currentTime: number;
declare const sampleRate: number;
