/**
 * WCLAP AudioWorklet Processor
 *
 * This processor runs in the audio rendering thread and handles:
 * - Real-time audio processing through the WCLAP plugin
 * - Parameter changes via message port
 * - MIDI note events
 *
 * The WASM module is pre-compiled in the main thread and transferred here
 * to avoid slow base64 decoding and compilation in the worklet context.
 */

import type { WClapParameterInfo, WClapPluginDescriptor } from "./wclap-host.js";

// Polyfill for AudioWorklet context (TextEncoder/TextDecoder not available)
if (!(globalThis as any).TextEncoder) {
  const TextCodec = function () {} as any;
  TextCodec.prototype.encode = function (str: string): Uint8Array {
    const binaryString = unescape(encodeURIComponent(str));
    const result = new Uint8Array(binaryString.length);
    for (let i = 0; i < binaryString.length; ++i) {
      result[i] = binaryString.charCodeAt(i);
    }
    return result;
  };
  TextCodec.prototype.decode = function (array: Uint8Array | ArrayBuffer): string {
    if (array instanceof ArrayBuffer) {
      array = new Uint8Array(array);
    } else if (ArrayBuffer.isView(array)) {
      array = new Uint8Array(array.buffer, array.byteOffset, array.byteLength);
    }
    let binaryString = "";
    for (let i = 0; i < (array as Uint8Array).length; ++i) {
      binaryString += String.fromCharCode((array as Uint8Array)[i]);
    }
    return decodeURIComponent(escape(binaryString));
  };
  (globalThis as any).TextEncoder = TextCodec;
  (globalThis as any).TextDecoder = TextCodec;
}

/**
 * Create a null-terminated C string as Uint8Array.
 * Uses String.fromCharCode(0) instead of \0 escape to avoid bundler escaping issues.
 */
function cString(str: string): Uint8Array {
  const encoded = new TextEncoder().encode(str);
  const result = new Uint8Array(encoded.length + 1);
  result.set(encoded);
  result[encoded.length] = 0; // Null terminator
  return result;
}

// Message types from main thread to processor
interface InitMessage {
  type: "init";
  wasmBytes: ArrayBuffer;
  sampleRate: number;
}

interface SetParameterMessage {
  type: "set-parameter";
  paramId: number;
  value: number;
}

interface NoteOnMessage {
  type: "note-on";
  channel: number;
  key: number;
  velocity: number;
}

interface NoteOffMessage {
  type: "note-off";
  channel: number;
  key: number;
}

interface GetParametersMessage {
  type: "get-parameters";
}

interface GetDescriptorMessage {
  type: "get-descriptor";
}

interface SetPatternMessage {
  type: "set-pattern";
  drum: "kick" | "snare" | "hihat" | "tom";
  pattern: boolean[]; // 16 steps, true = hit
}

interface SetBassPatternMessage {
  type: "set-bass-pattern";
  pattern: Array<{ note: number; velocity: number; slide: boolean } | null>; // 16 steps
}

interface SetSequencerMessage {
  type: "set-sequencer";
  tempo?: number;
  playing?: boolean;
  swing?: number;
}

interface GetPatternsMessage {
  type: "get-patterns";
}

type ProcessorMessage =
  | InitMessage
  | SetParameterMessage
  | NoteOnMessage
  | NoteOffMessage
  | GetParametersMessage
  | GetDescriptorMessage
  | SetPatternMessage
  | SetBassPatternMessage
  | SetSequencerMessage
  | GetPatternsMessage;

// Message types from processor to main thread
interface InitializedMessage {
  type: "initialized";
  descriptor: WClapPluginDescriptor | null;
  parameters: WClapParameterInfo[];
  hasNoteInput: boolean;
  inputChannels: number;
  outputChannels: number;
}

interface ErrorMessage {
  type: "error";
  error: string;
}

interface ParametersMessage {
  type: "parameters";
  parameters: WClapParameterInfo[];
}

interface DescriptorMessage {
  type: "descriptor";
  descriptor: WClapPluginDescriptor | null;
}

interface StepUpdateMessage {
  type: "step-update";
  step: number;
}

interface PatternsMessage {
  type: "patterns";
  patterns: Record<string, boolean[]>;
  tempo: number;
  playing: boolean;
}

type ProcessorOutputMessage =
  | InitializedMessage
  | ErrorMessage
  | ParametersMessage
  | DescriptorMessage
  | StepUpdateMessage
  | PatternsMessage;

/**
 * Minimal WCLAP host for AudioWorklet context
 * Receives a pre-compiled WebAssembly.Module for fast instantiation
 */
class WorkletWClapHost {
  private wasmInstance: WebAssembly.Instance | null = null;
  private wasmMemory: WebAssembly.Memory | null = null;
  private pluginPtr = 0;
  private paramsExtPtr = 0;
  private notePortsExtPtr = 0;

  private sampleRate = 48000;
  private maxBlockSize = 128;
  private isActivated = false;
  private isProcessing = false;

  private hostPtr = 0;
  private inputBufferPtr = 0;
  private outputBufferPtr = 0;
  private inputChannelPtrsPtr = 0;
  private outputChannelPtrsPtr = 0;
  private audioInputsPtr = 0;
  private audioOutputsPtr = 0;
  private processPtr = 0;
  private eventBufferPtr = 0;
  private inputEventsPtr = 0;
  private eventCount = 0;

  private descriptor: WClapPluginDescriptor | null = null;
  private parameters: WClapParameterInfo[] = [];
  private inputChannelCount = 0;
  private outputChannelCount = 2;
  private hasNoteInput = false;

  // Pre-allocated event arrays to avoid GC in audio thread
  private pendingParamChanges: Array<{ paramId: number; value: number }> = [];
  private pendingNoteEvents: Array<{
    type: "on" | "off";
    channel: number;
    key: number;
    velocity: number;
  }> = [];
  private paramChangeCount = 0;
  private noteEventCount = 0;

  // Pre-allocated views for audio processing (avoid allocations in process())
  private memoryView: DataView | null = null;
  private inputViews: Float32Array[] = [];
  private outputViews: Float32Array[] = [];

  /**
   * Initialize from raw WASM bytes
   * Compiles and instantiates the module in the worklet context.
   * Note: WebAssembly.Module cannot be transferred to AudioWorklet in iframe contexts,
   * so we must compile from bytes here instead of receiving a pre-compiled module.
   */
  async initFromBytes(wasmBytes: ArrayBuffer, sampleRate: number): Promise<void> {
    this.sampleRate = sampleRate;

    // Create imports for the module
    // Note: Don't provide __indirect_function_table - the WASM exports its own
    const imports = {
      wasi_snapshot_preview1: {
        proc_exit: () => {},
        fd_write: () => 0,
        fd_read: () => 0,
        fd_close: () => 0,
        fd_seek: () => 0,
        fd_fdstat_get: () => 0,
        environ_sizes_get: () => 0,
        environ_get: () => 0,
        clock_time_get: () => 0,
      },
    };

    // Compile and instantiate from bytes
    const wasmModule = await WebAssembly.compile(wasmBytes);
    this.wasmInstance = await WebAssembly.instantiate(wasmModule, imports);
    this.wasmMemory = this.wasmInstance.exports.memory as WebAssembly.Memory;

    // Call _initialize to run global constructors (static initialization)
    // This is required for proper initialization of static data in the plugin
    const initializeFn = this.wasmInstance.exports._initialize as (() => void) | undefined;
    if (initializeFn) {
      initializeFn();
    }

    await this.initializeClapEntry();

    // Activate with worklet's typical block size
    this.activate(sampleRate, 128);
    this.startProcessing();
  }

  private async initializeClapEntry(): Promise<void> {
    if (!this.wasmInstance || !this.wasmMemory) {
      throw new Error("WASM not loaded");
    }

    const exports = this.wasmInstance.exports;
    const memory = this.wasmMemory;
    const malloc = exports.malloc as (size: number) => number;
    const view = new DataView(memory.buffer);
    const funcTable = exports.__indirect_function_table as WebAssembly.Table;

    // Get clap_entry
    const clapEntryPtr = (exports.clap_entry as WebAssembly.Global).value as number;
    if (!clapEntryPtr) {
      throw new Error("No clap_entry export");
    }

    // Read entry function pointers (skip version - 12 bytes)
    const entryInitPtr = view.getUint32(clapEntryPtr + 12, true);
    const entryGetFactoryPtr = view.getUint32(clapEntryPtr + 20, true);

    // Call init
    const initFn = funcTable.get(entryInitPtr) as (path: number) => boolean;
    if (!initFn(0)) {
      throw new Error("CLAP entry init failed");
    }

    // Get factory
    const factoryIdBytes = cString("clap.plugin-factory");
    const factoryIdPtr = malloc(factoryIdBytes.length);
    new Uint8Array(memory.buffer, factoryIdPtr, factoryIdBytes.length).set(factoryIdBytes);

    const getFactoryFn = funcTable.get(entryGetFactoryPtr) as (id: number) => number;
    const factoryPtr = getFactoryFn(factoryIdPtr);
    if (!factoryPtr) {
      throw new Error("Failed to get factory");
    }

    // Get factory functions
    const getPluginCountPtr = view.getUint32(factoryPtr, true);
    const getPluginDescriptorPtr = view.getUint32(factoryPtr + 4, true);
    const createPluginPtr = view.getUint32(factoryPtr + 8, true);

    const getPluginCountFn = funcTable.get(getPluginCountPtr) as (factory: number) => number;
    if (getPluginCountFn(factoryPtr) === 0) {
      throw new Error("No plugins in factory");
    }

    // Get descriptor
    const getPluginDescriptorFn = funcTable.get(getPluginDescriptorPtr) as (
      factory: number,
      index: number
    ) => number;
    const descriptorPtr = getPluginDescriptorFn(factoryPtr, 0);
    if (!descriptorPtr) {
      throw new Error("Failed to get descriptor");
    }

    this.descriptor = this.parseDescriptor(descriptorPtr);

    // Create host struct
    this.hostPtr = this.createHostStruct(malloc, view);

    // Get plugin ID
    const pluginIdPtr = view.getUint32(descriptorPtr + 12, true);

    // Create plugin
    const createPluginFn = funcTable.get(createPluginPtr) as (
      factory: number,
      host: number,
      pluginId: number
    ) => number;
    this.pluginPtr = createPluginFn(factoryPtr, this.hostPtr, pluginIdPtr);
    if (!this.pluginPtr) {
      throw new Error("Failed to create plugin");
    }

    // Init plugin
    const pluginInitPtr = view.getUint32(this.pluginPtr + 8, true);
    const pluginInitFn = funcTable.get(pluginInitPtr) as (plugin: number) => boolean;
    if (!pluginInitFn(this.pluginPtr)) {
      throw new Error("Plugin init failed");
    }

    // Get extensions
    const getExtensionPtr = view.getUint32(this.pluginPtr + 40, true);
    const getExtensionFn = funcTable.get(getExtensionPtr) as (
      plugin: number,
      id: number
    ) => number;

    const paramsIdBytes = cString("clap.params");
    const paramsIdPtr = malloc(paramsIdBytes.length);
    new Uint8Array(memory.buffer, paramsIdPtr, paramsIdBytes.length).set(paramsIdBytes);
    this.paramsExtPtr = getExtensionFn(this.pluginPtr, paramsIdPtr);

    const audioPortsIdBytes = cString("clap.audio-ports");
    const audioPortsIdPtr = malloc(audioPortsIdBytes.length);
    new Uint8Array(memory.buffer, audioPortsIdPtr, audioPortsIdBytes.length).set(audioPortsIdBytes);
    const audioPortsExtPtr = getExtensionFn(this.pluginPtr, audioPortsIdPtr);

    const notePortsIdBytes = cString("clap.note-ports");
    const notePortsIdPtr = malloc(notePortsIdBytes.length);
    new Uint8Array(memory.buffer, notePortsIdPtr, notePortsIdBytes.length).set(notePortsIdBytes);
    this.notePortsExtPtr = getExtensionFn(this.pluginPtr, notePortsIdPtr);

    // Query parameters
    if (this.paramsExtPtr) {
      this.queryParameters();
    }

    // Query ports
    if (audioPortsExtPtr) {
      const countPtr = view.getUint32(audioPortsExtPtr, true);
      const countFn = funcTable.get(countPtr) as (plugin: number, isInput: number) => number;
      const inputCount = countFn(this.pluginPtr, 1);
      const outputCount = countFn(this.pluginPtr, 0);
      this.inputChannelCount = inputCount > 0 ? 2 : 0;
      this.outputChannelCount = outputCount > 0 ? 2 : 0;
    }

    if (this.notePortsExtPtr) {
      const countPtr = view.getUint32(this.notePortsExtPtr, true);
      const countFn = funcTable.get(countPtr) as (plugin: number, isInput: number) => number;
      this.hasNoteInput = countFn(this.pluginPtr, 1) > 0;
    }
  }

  private parseDescriptor(ptr: number): WClapPluginDescriptor {
    if (!this.wasmMemory) throw new Error("No WASM memory");
    const view = new DataView(this.wasmMemory.buffer);

    const readString = (strPtr: number): string => {
      if (!strPtr) return "";
      const bytes = new Uint8Array(this.wasmMemory!.buffer, strPtr);
      let end = 0;
      while (bytes[end] !== 0 && end < 256) end++;
      return new TextDecoder().decode(bytes.subarray(0, end));
    };

    let offset = ptr + 12; // Skip version
    const idPtr = view.getUint32(offset, true);
    const namePtr = view.getUint32(offset + 4, true);
    const vendorPtr = view.getUint32(offset + 8, true);
    view.getUint32(offset + 12, true); // url
    view.getUint32(offset + 16, true); // manual_url
    view.getUint32(offset + 20, true); // support_url
    const versionPtr = view.getUint32(offset + 24, true);
    const descriptionPtr = view.getUint32(offset + 28, true);
    const featuresPtr = view.getUint32(offset + 32, true);

    const features: string[] = [];
    if (featuresPtr) {
      let i = 0;
      while (true) {
        const featurePtr = view.getUint32(featuresPtr + i * 4, true);
        if (!featurePtr) break;
        features.push(readString(featurePtr));
        i++;
      }
    }

    return {
      id: readString(idPtr),
      name: readString(namePtr),
      vendor: readString(vendorPtr),
      version: readString(versionPtr),
      description: readString(descriptionPtr),
      features,
    };
  }

  private createHostStruct(malloc: (size: number) => number, view: DataView): number {
    if (!this.wasmMemory) throw new Error("No WASM memory");

    const ptr = malloc(48);
    let offset = ptr;

    // Version
    view.setUint32(offset, 1, true);
    view.setUint32(offset + 4, 2, true);
    view.setUint32(offset + 8, 0, true);
    offset += 12;

    // host_data
    view.setUint32(offset, 0, true);
    offset += 4;

    // Strings (use cString to avoid escape sequence issues in bundled code)
    const strs = ["MPlug Worklet Host", "MPlug", "", "1.0.0"];
    for (const s of strs) {
      const bytes = cString(s);
      const sPtr = malloc(bytes.length);
      new Uint8Array(this.wasmMemory.buffer, sPtr, bytes.length).set(bytes);
      view.setUint32(offset, sPtr, true);
      offset += 4;
    }

    // Function pointers (null)
    for (let i = 0; i < 4; i++) {
      view.setUint32(offset, 0, true);
      offset += 4;
    }

    return ptr;
  }

  private queryParameters(): void {
    if (!this.wasmInstance || !this.wasmMemory || !this.paramsExtPtr) return;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports.__indirect_function_table as WebAssembly.Table;
    const malloc = this.wasmInstance.exports.malloc as (size: number) => number;

    const countPtr = view.getUint32(this.paramsExtPtr, true);
    const countFn = funcTable.get(countPtr) as (plugin: number) => number;
    const count = countFn(this.pluginPtr);

    const getInfoPtr = view.getUint32(this.paramsExtPtr + 4, true);
    const getInfoFn = funcTable.get(getInfoPtr) as (
      plugin: number,
      index: number,
      info: number
    ) => boolean;

    const infoPtr = malloc(1328); // sizeof(clap_param_info) with alignment = 1320

    this.parameters = [];
    for (let i = 0; i < count; i++) {
      if (getInfoFn(this.pluginPtr, i, infoPtr)) {
        const id = view.getUint32(infoPtr, true);
        const flags = view.getUint32(infoPtr + 4, true);
        const nameBytes = new Uint8Array(this.wasmMemory.buffer, infoPtr + 12, 256);
        let nameEnd = 0;
        while (nameBytes[nameEnd] !== 0 && nameEnd < 256) nameEnd++;
        const name = new TextDecoder().decode(nameBytes.subarray(0, nameEnd));
        // clap_param_info struct layout (with alignment padding):
        // id: 0 (4), flags: 4 (4), cookie: 8 (4), name: 12 (256), module: 268 (1024)
        // padding: 1292 (4), min_value: 1296 (8), max_value: 1304 (8), default_value: 1312 (8)
        const minValue = view.getFloat64(infoPtr + 1296, true);
        const maxValue = view.getFloat64(infoPtr + 1304, true);
        const defaultValue = view.getFloat64(infoPtr + 1312, true);

        this.parameters.push({
          id,
          name,
          minValue,
          maxValue,
          defaultValue,
          flags,
          isStepped: (flags & 1) !== 0,
          isHidden: (flags & 4) !== 0,
          isReadOnly: (flags & 8) !== 0,
          isAutomatable: (flags & 32) !== 0,
        });
      }
    }
  }

  activate(sampleRate: number, maxBlockSize: number): boolean {
    if (!this.wasmInstance || !this.wasmMemory || !this.pluginPtr) return false;
    if (this.isActivated) return true;

    this.sampleRate = sampleRate;
    this.maxBlockSize = maxBlockSize;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports.__indirect_function_table as WebAssembly.Table;
    const malloc = this.wasmInstance.exports.malloc as (size: number) => number;

    const activatePtr = view.getUint32(this.pluginPtr + 16, true);
    const activateFn = funcTable.get(activatePtr) as (
      plugin: number,
      sampleRate: number,
      minFrames: number,
      maxFrames: number
    ) => boolean;

    if (!activateFn(this.pluginPtr, sampleRate, 1, maxBlockSize)) {
      return false;
    }

    // Allocate buffers
    const bufferBytes = maxBlockSize * 4;
    this.inputBufferPtr = malloc(bufferBytes * Math.max(this.inputChannelCount, 1));
    this.outputBufferPtr = malloc(bufferBytes * this.outputChannelCount);

    this.inputChannelPtrsPtr = malloc(Math.max(this.inputChannelCount, 1) * 4);
    this.outputChannelPtrsPtr = malloc(this.outputChannelCount * 4);

    for (let i = 0; i < Math.max(this.inputChannelCount, 1); i++) {
      view.setUint32(
        this.inputChannelPtrsPtr + i * 4,
        this.inputBufferPtr + i * bufferBytes,
        true
      );
    }
    for (let i = 0; i < this.outputChannelCount; i++) {
      view.setUint32(
        this.outputChannelPtrsPtr + i * 4,
        this.outputBufferPtr + i * bufferBytes,
        true
      );
    }

    this.audioInputsPtr = malloc(24);
    this.audioOutputsPtr = malloc(24);

    if (this.inputChannelCount > 0) {
      view.setUint32(this.audioInputsPtr, this.inputChannelPtrsPtr, true);
      view.setUint32(this.audioInputsPtr + 4, 0, true);
      view.setUint32(this.audioInputsPtr + 8, this.inputChannelCount, true);
      view.setUint32(this.audioInputsPtr + 12, 0, true);
      view.setUint32(this.audioInputsPtr + 16, 0, true);
    }

    view.setUint32(this.audioOutputsPtr, this.outputChannelPtrsPtr, true);
    view.setUint32(this.audioOutputsPtr + 4, 0, true);
    view.setUint32(this.audioOutputsPtr + 8, this.outputChannelCount, true);
    view.setUint32(this.audioOutputsPtr + 12, 0, true);
    view.setUint32(this.audioOutputsPtr + 16, 0, true);

    this.eventBufferPtr = malloc(64 * 48);
    this.inputEventsPtr = malloc(8);
    this.processPtr = malloc(64);

    // Pre-allocate views for audio thread (avoid allocations in process())
    this.memoryView = new DataView(this.wasmMemory.buffer);

    // Pre-allocate input/output Float32Array views
    this.inputViews = [];
    for (let ch = 0; ch < Math.max(this.inputChannelCount, 1); ch++) {
      const channelPtr = view.getUint32(this.inputChannelPtrsPtr + ch * 4, true);
      this.inputViews.push(new Float32Array(this.wasmMemory.buffer, channelPtr, maxBlockSize));
    }
    this.outputViews = [];
    for (let ch = 0; ch < this.outputChannelCount; ch++) {
      const channelPtr = view.getUint32(this.outputChannelPtrsPtr + ch * 4, true);
      this.outputViews.push(new Float32Array(this.wasmMemory.buffer, channelPtr, maxBlockSize));
    }

    // Pre-allocate event arrays with fixed capacity
    this.pendingParamChanges = new Array(64);
    this.pendingNoteEvents = new Array(64);
    this.paramChangeCount = 0;
    this.noteEventCount = 0;

    this.isActivated = true;
    return true;
  }

  startProcessing(): boolean {
    if (!this.wasmInstance || !this.wasmMemory || !this.pluginPtr) return false;
    if (!this.isActivated || this.isProcessing) return this.isProcessing;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports.__indirect_function_table as WebAssembly.Table;

    const startPtr = view.getUint32(this.pluginPtr + 24, true);
    const startFn = funcTable.get(startPtr) as (plugin: number) => boolean;

    this.isProcessing = startFn(this.pluginPtr);
    return this.isProcessing;
  }

  setParameter(paramId: number, value: number): void {
    if (this.paramChangeCount < this.pendingParamChanges.length) {
      const slot = this.pendingParamChanges[this.paramChangeCount];
      if (slot) {
        slot.paramId = paramId;
        slot.value = value;
      } else {
        this.pendingParamChanges[this.paramChangeCount] = { paramId, value };
      }
      this.paramChangeCount++;
    }
  }

  noteOn(channel: number, key: number, velocity: number): void {
    if (this.noteEventCount < this.pendingNoteEvents.length) {
      const slot = this.pendingNoteEvents[this.noteEventCount];
      if (slot) {
        slot.type = "on";
        slot.channel = channel;
        slot.key = key;
        slot.velocity = velocity;
      } else {
        this.pendingNoteEvents[this.noteEventCount] = { type: "on", channel, key, velocity };
      }
      this.noteEventCount++;
    }
  }

  noteOff(channel: number, key: number): void {
    if (this.noteEventCount < this.pendingNoteEvents.length) {
      const slot = this.pendingNoteEvents[this.noteEventCount];
      if (slot) {
        slot.type = "off";
        slot.channel = channel;
        slot.key = key;
        slot.velocity = 0;
      } else {
        this.pendingNoteEvents[this.noteEventCount] = { type: "off", channel, key, velocity: 0 };
      }
      this.noteEventCount++;
    }
  }

  process(inputs: Float32Array[], outputs: Float32Array[], frameCount: number): void {
    if (!this.wasmInstance || !this.memoryView || !this.pluginPtr || !this.isProcessing) {
      // Pass-through or silence
      for (let ch = 0; ch < outputs.length; ch++) {
        if (inputs.length > ch) {
          outputs[ch].set(inputs[ch].subarray(0, frameCount));
        } else {
          outputs[ch].fill(0);
        }
      }
      return;
    }

    const view = this.memoryView;
    const funcTable = this.wasmInstance.exports.__indirect_function_table as WebAssembly.Table;

    // Copy input to WASM using pre-allocated views
    for (let ch = 0; ch < Math.min(inputs.length, this.inputChannelCount); ch++) {
      this.inputViews[ch].set(inputs[ch].subarray(0, frameCount));
    }

    // Build events from pre-allocated arrays
    this.eventCount = 0;
    let eventOffset = 0;

    for (let i = 0; i < this.paramChangeCount; i++) {
      const change = this.pendingParamChanges[i];
      const ptr = this.eventBufferPtr + eventOffset;
      view.setUint32(ptr, 48, true);
      view.setUint32(ptr + 4, 0, true);
      view.setUint16(ptr + 8, 0, true);
      view.setUint16(ptr + 10, 5, true);
      view.setUint32(ptr + 12, 0, true);
      view.setUint32(ptr + 16, change.paramId, true);
      view.setUint32(ptr + 20, 0, true);
      view.setInt32(ptr + 24, -1, true);
      view.setInt16(ptr + 28, -1, true);
      view.setInt16(ptr + 30, -1, true);
      view.setInt16(ptr + 32, -1, true);
      view.setFloat64(ptr + 40, change.value, true);
      eventOffset += 48;
      this.eventCount++;
    }
    this.paramChangeCount = 0; // Reset counter, don't reallocate array

    for (let i = 0; i < this.noteEventCount; i++) {
      const note = this.pendingNoteEvents[i];
      const ptr = this.eventBufferPtr + eventOffset;
      view.setUint32(ptr, 48, true);  // Use 48-byte stride to match param events
      view.setUint32(ptr + 4, 0, true);
      view.setUint16(ptr + 8, 0, true);
      view.setUint16(ptr + 10, note.type === "on" ? 0 : 1, true);
      view.setUint32(ptr + 12, 0, true);
      view.setInt32(ptr + 16, -1, true);
      view.setInt16(ptr + 20, 0, true);
      view.setInt16(ptr + 22, note.channel, true);
      view.setInt16(ptr + 24, note.key, true);
      view.setFloat64(ptr + 32, note.velocity, true);
      eventOffset += 48;
      this.eventCount++;
    }
    this.noteEventCount = 0; // Reset counter, don't reallocate array

    // Set up input events
    view.setUint32(this.inputEventsPtr, this.eventCount, true);
    view.setUint32(this.inputEventsPtr + 4, this.eventBufferPtr, true);

    // Build process struct
    let pOffset = this.processPtr;
    view.setBigInt64(pOffset, BigInt(-1), true);
    pOffset += 8;
    view.setUint32(pOffset, frameCount, true);
    pOffset += 4;
    view.setUint32(pOffset, 0, true);
    pOffset += 4;
    view.setUint32(pOffset, this.inputChannelCount > 0 ? this.audioInputsPtr : 0, true);
    pOffset += 4;
    view.setUint32(pOffset, this.audioOutputsPtr, true);
    pOffset += 4;
    view.setUint32(pOffset, this.inputChannelCount > 0 ? 1 : 0, true);
    pOffset += 4;
    view.setUint32(pOffset, 1, true);
    pOffset += 4;
    view.setUint32(pOffset, this.eventCount > 0 ? this.inputEventsPtr : 0, true);
    pOffset += 4;
    view.setUint32(pOffset, 0, true);

    // Process
    const processPtr = view.getUint32(this.pluginPtr + 36, true);
    const processFn = funcTable.get(processPtr) as (plugin: number, process: number) => number;
    processFn(this.pluginPtr, this.processPtr);

    // Copy output from WASM using pre-allocated views
    for (let ch = 0; ch < Math.min(outputs.length, this.outputChannelCount); ch++) {
      outputs[ch].set(this.outputViews[ch].subarray(0, frameCount));
    }
  }

  getDescriptor(): WClapPluginDescriptor | null {
    return this.descriptor;
  }

  getParameters(): WClapParameterInfo[] {
    return this.parameters;
  }

  hasNoteInputPort(): boolean {
    return this.hasNoteInput;
  }

  getInputChannelCount(): number {
    return this.inputChannelCount;
  }

  getOutputChannelCount(): number {
    return this.outputChannelCount;
  }
}

// MIDI note numbers for drum sounds
const DRUM_NOTES = {
  kick: 36,
  snare: 38,
  hihat: 42,
  tom: 48,
} as const;

/**
 * AudioWorkletProcessor for WCLAP plugins
 *
 * Receives a pre-compiled WebAssembly.Module from the main thread
 * for fast instantiation in the worklet context.
 */
class WClapProcessor extends AudioWorkletProcessor {
  private host: WorkletWClapHost | null = null;
  private initialized = false;

  // Sequencer state
  private seqTempo = 120;
  private seqPlaying = true;
  private seqSwing = 0;
  private seqPhase = 0; // Phase in beats (0.0 - 4.0)
  private seqCurrentStep = -1;
  private seqLastReportedStep = -1; // For UI updates (rate-limited)
  private seqPatterns: Record<keyof typeof DRUM_NOTES, boolean[]> = {
    kick: [true, false, false, false, true, false, false, false, true, false, false, false, true, false, false, false],
    snare: [false, false, false, false, true, false, false, false, false, false, false, false, true, false, false, false],
    hihat: [true, false, true, false, true, false, true, false, true, false, true, false, true, false, true, false],
    tom: [false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false],
  };

  // Bass sequencer state (for Chat303 style synths)
  private bassPattern: Array<{ note: number; velocity: number; slide: boolean } | null> = new Array(16).fill(null);
  private bassCurrentNote = -1; // Currently playing note (-1 = none)

  constructor() {
    super();
    this.port.onmessage = this.handleMessage.bind(this);
  }

  private async handleMessage(event: MessageEvent<ProcessorMessage>): Promise<void> {
    const message = event.data;

    switch (message.type) {
      case "init":
        try {
          this.host = new WorkletWClapHost();
          // Compile and instantiate from bytes in the worklet
          await this.host.initFromBytes(message.wasmBytes, message.sampleRate);
          this.initialized = true;

          const response: InitializedMessage = {
            type: "initialized",
            descriptor: this.host.getDescriptor(),
            parameters: this.host.getParameters(),
            hasNoteInput: this.host.hasNoteInputPort(),
            inputChannels: this.host.getInputChannelCount(),
            outputChannels: this.host.getOutputChannelCount(),
          };
          this.port.postMessage(response);
        } catch (error) {
          const response: ErrorMessage = {
            type: "error",
            error: error instanceof Error ? error.message : String(error),
          };
          this.port.postMessage(response);
        }
        break;

      case "set-parameter":
        if (this.host) {
          this.host.setParameter(message.paramId, message.value);
        }
        break;

      case "note-on":
        if (this.host) {
          this.host.noteOn(message.channel, message.key, message.velocity);
        }
        break;

      case "note-off":
        if (this.host) {
          this.host.noteOff(message.channel, message.key);
        }
        break;

      case "get-parameters":
        if (this.host) {
          const response: ParametersMessage = {
            type: "parameters",
            parameters: this.host.getParameters(),
          };
          this.port.postMessage(response);
        }
        break;

      case "get-descriptor":
        if (this.host) {
          const response: DescriptorMessage = {
            type: "descriptor",
            descriptor: this.host.getDescriptor(),
          };
          this.port.postMessage(response);
        }
        break;

      case "set-pattern":
        if (message.drum in this.seqPatterns) {
          // Ensure pattern is exactly 16 steps
          this.seqPatterns[message.drum] = message.pattern.slice(0, 16);
          while (this.seqPatterns[message.drum].length < 16) {
            this.seqPatterns[message.drum].push(false);
          }
        }
        break;

      case "set-bass-pattern":
        // Ensure pattern is exactly 16 steps
        this.bassPattern = message.pattern.slice(0, 16);
        while (this.bassPattern.length < 16) {
          this.bassPattern.push(null);
        }
        break;

      case "set-sequencer":
        if (message.tempo !== undefined) {
          this.seqTempo = Math.max(60, Math.min(240, message.tempo));
        }
        if (message.playing !== undefined) {
          this.seqPlaying = message.playing;
          if (!message.playing) {
            this.seqPhase = 0;
            this.seqCurrentStep = -1;
            this.seqLastReportedStep = -1;
          }
        }
        if (message.swing !== undefined) {
          this.seqSwing = Math.max(0, Math.min(100, message.swing));
        }
        break;

      case "get-patterns":
        {
          const response: PatternsMessage = {
            type: "patterns",
            patterns: { ...this.seqPatterns },
            tempo: this.seqTempo,
            playing: this.seqPlaying,
          };
          this.port.postMessage(response);
        }
        break;
    }
  }

  process(
    inputs: Float32Array[][],
    outputs: Float32Array[][],
    _parameters: Record<string, Float32Array>
  ): boolean {
    if (!this.initialized || !this.host) {
      // Output silence when not initialized
      for (const output of outputs) {
        for (const channel of output) {
          channel.fill(0);
        }
      }
      return true;
    }

    const inputChannels = inputs[0] || [];
    const outputChannels = outputs[0] || [];
    const frameCount = outputChannels.length > 0 ? outputChannels[0].length : 128;

    // Run sequencer
    if (this.seqPlaying) {
      const beatsPerSample = this.seqTempo / (60.0 * sampleRate);

      for (let frame = 0; frame < frameCount; frame++) {
        // Calculate current step (16 steps = 4 beats)
        const step = Math.floor(this.seqPhase * 4) % 16;

        if (step !== this.seqCurrentStep) {
          this.seqCurrentStep = step;

          // Trigger drums based on patterns
          for (const [drum, pattern] of Object.entries(this.seqPatterns)) {
            if (pattern[step]) {
              const note = DRUM_NOTES[drum as keyof typeof DRUM_NOTES];
              this.host.noteOn(0, note, 0.9);
            }
          }

          // Trigger bass based on pattern
          const bassStep = this.bassPattern[step];
          if (bassStep !== null) {
            // Check if we need to send note-off for the previous note
            // For slides, we keep the previous note on (the synth handles portamento)
            if (this.bassCurrentNote !== -1 && !bassStep.slide) {
              this.host.noteOff(0, this.bassCurrentNote);
            }

            // Send note-on with velocity (high velocity = accent)
            this.host.noteOn(0, bassStep.note, bassStep.velocity);
            this.bassCurrentNote = bassStep.note;
          } else {
            // Rest - turn off the current note
            if (this.bassCurrentNote !== -1) {
              this.host.noteOff(0, this.bassCurrentNote);
              this.bassCurrentNote = -1;
            }
          }

          // Send step update to UI (rate-limited - only when step changes)
          if (step !== this.seqLastReportedStep) {
            this.seqLastReportedStep = step;
            this.port.postMessage({ type: "step-update", step });
          }
        }

        this.seqPhase += beatsPerSample;
        if (this.seqPhase >= 4.0) {
          this.seqPhase -= 4.0;
        }
      }
    }

    if (outputChannels.length > 0) {
      this.host.process(inputChannels, outputChannels, frameCount);
    }

    return true;
  }
}

registerProcessor("wclap-processor", WClapProcessor);
