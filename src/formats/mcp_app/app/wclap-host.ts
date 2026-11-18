/**
 * JavaScript WCLAP Host - Loads and hosts WCLAP (WebAssembly CLAP) plugins in the browser.
 *
 * This module provides a bridge between the browser's WebAudio API and WCLAP plugins,
 * allowing CLAP plugins compiled to WebAssembly to run in the browser.
 */

// CLAP constants
const CLAP_VERSION_MAJOR = 1;
const CLAP_VERSION_MINOR = 2;
const CLAP_VERSION_REVISION = 0;

const CLAP_PROCESS_ERROR = 0;
const CLAP_PROCESS_CONTINUE = 1;
const CLAP_PROCESS_CONTINUE_IF_NOT_QUIET = 2;
const CLAP_PROCESS_TAIL = 3;
const CLAP_PROCESS_SLEEP = 4;

const CLAP_PLUGIN_FACTORY_ID = "clap.plugin-factory";
const CLAP_EXT_PARAMS = "clap.params";
const CLAP_EXT_AUDIO_PORTS = "clap.audio-ports";
const CLAP_EXT_NOTE_PORTS = "clap.note-ports";
const CLAP_EXT_STATE = "clap.state";

const CLAP_CORE_EVENT_SPACE_ID = 0;
const CLAP_EVENT_PARAM_VALUE = 5;
const CLAP_EVENT_NOTE_ON = 0;
const CLAP_EVENT_NOTE_OFF = 1;

const CLAP_NAME_SIZE = 256;

// CLAP struct sizes (32-bit pointers in WASM)
const SIZEOF_CLAP_VERSION = 12; // 3 uint32
const SIZEOF_CLAP_HOST = 48; // version + pointers + strings
const SIZEOF_CLAP_AUDIO_BUFFER = 24; // 6 uint32 (data32, data64, channel_count, latency, constant_mask, padding)
const SIZEOF_CLAP_PROCESS = 64; // See clap/process.h
const SIZEOF_CLAP_EVENT_HEADER = 16; // 4 uint32
const SIZEOF_CLAP_EVENT_PARAM_VALUE = 40; // header + param fields
const SIZEOF_CLAP_EVENT_NOTE = 32; // header + note fields
const SIZEOF_CLAP_INPUT_EVENTS = 8; // 2 function pointers
const SIZEOF_CLAP_OUTPUT_EVENTS = 8; // 2 function pointers
const SIZEOF_CLAP_PARAM_INFO = 344; // id + flags + cookie + name[256] + module[256] + min/max/default

/**
 * Parameter information from the plugin
 */
export interface WClapParameterInfo {
  id: number;
  name: string;
  minValue: number;
  maxValue: number;
  defaultValue: number;
  flags: number;
  isStepped: boolean;
  isHidden: boolean;
  isReadOnly: boolean;
  isAutomatable: boolean;
  menuItems?: { label: string; value: number }[] | null;
  display?: WClapParameterDisplay | null;
}

/**
 * Display rules generated at build time from mplug::formatParameterValue()'s
 * tables (precision, unit suffix, separator), so web readouts match the host's.
 */
export interface WClapParameterDisplay {
  precision: number;
  suffix: string;
  separator: string;
  pan: boolean;
  hertz: boolean;
}

/**
 * Plugin descriptor information
 */
export interface WClapPluginDescriptor {
  id: string;
  name: string;
  vendor: string;
  version: string;
  description: string;
  features: string[];
}

/**
 * Pending parameter change to be sent to the audio thread
 */
interface PendingParamChange {
  paramId: number;
  value: number;
}

/**
 * Pending MIDI note event
 */
interface PendingNoteEvent {
  type: "on" | "off";
  channel: number;
  key: number;
  velocity: number;
}

/**
 * State to transfer to AudioWorklet for shared memory processing
 */
export interface WorkletState {
  memory: WebAssembly.Memory;
  funcTableBuffer: SharedArrayBuffer;
  pluginPtr: number;
  processPtr: number;
  pluginProcessFnIndex: number;
  inputBufferPtr: number;
  outputBufferPtr: number;
  inputChannelPtrsPtr: number;
  outputChannelPtrsPtr: number;
  audioInputsPtr: number;
  audioOutputsPtr: number;
  eventBufferPtr: number;
  inputEventsPtr: number;
  inputChannelCount: number;
  outputChannelCount: number;
  maxBlockSize: number;
}

/**
 * WCLAP Host - Manages a single WCLAP plugin instance
 *
 * This host runs in the main thread and handles all WASM initialization.
 * For AudioWorklet usage, call getWorkletState() after activation to get
 * the shared memory and pointers needed for real-time processing.
 */
export class WClapHost {
  private wasmInstance: WebAssembly.Instance | null = null;
  private wasmMemory: WebAssembly.Memory | null = null;
  private funcTable: WebAssembly.Table | null = null;
  private pluginPtr = 0;
  private paramsExtPtr = 0;
  private audioPortsExtPtr = 0;
  private notePortsExtPtr = 0;
  private stateExtPtr = 0;
  private pluginProcessFnIndex = 0;

  private sampleRate = 48000;
  private maxBlockSize = 128;
  private isActivated = false;
  private isProcessing = false;

  // WASM memory allocations
  private hostPtr = 0;
  private inputBufferPtr = 0;
  private outputBufferPtr = 0;
  private audioInputsPtr = 0;
  private audioOutputsPtr = 0;
  private inputChannelPtrsPtr = 0;
  private outputChannelPtrsPtr = 0;
  private processPtr = 0;
  private inputEventsPtr = 0;
  private outputEventsPtr = 0;
  private eventBufferPtr = 0;
  private eventCount = 0;

  // Cached plugin info
  private descriptor: WClapPluginDescriptor | null = null;
  private parameters: WClapParameterInfo[] = [];
  private inputChannelCount = 2;
  private outputChannelCount = 2;
  private hasNoteInput = false;

  // Pending events (thread-safe queue via message passing)
  private pendingParamChanges: PendingParamChange[] = [];
  private pendingNoteEvents: PendingNoteEvent[] = [];

  /**
   * Load a WCLAP plugin from a base64-encoded WASM module
   */
  async loadFromBase64(wasmBase64: string): Promise<void> {
    const binaryString = atob(wasmBase64);
    const bytes = new Uint8Array(binaryString.length);
    for (let i = 0; i < binaryString.length; i++) {
      bytes[i] = binaryString.charCodeAt(i);
    }
    await this.loadFromBytes(bytes.buffer);
  }

  /**
   * Load a WCLAP plugin from raw WASM bytes
   *
   * Uses shared memory for AudioWorklet access when available.
   */
  async loadFromBytes(wasmBytes: ArrayBuffer): Promise<void> {
    // Create shared memory for AudioWorklet access
    // SharedArrayBuffer requires cross-origin isolation headers
    let memory: WebAssembly.Memory;
    try {
      memory = new WebAssembly.Memory({
        initial: 256,
        maximum: 512,
        shared: true,
      });
    } catch {
      // Fall back to non-shared memory if SharedArrayBuffer not available
      console.warn("SharedArrayBuffer not available, falling back to non-shared memory");
      memory = new WebAssembly.Memory({
        initial: 256,
        maximum: 512,
      });
    }

    // Create host callback imports for WASM
    const imports = this.createWasmImports(memory);

    // Instantiate the WASM module
    const result = await WebAssembly.instantiate(wasmBytes, imports);
    this.wasmInstance = result.instance;
    // Use the memory from exports (module may have its own memory)
    this.wasmMemory = this.wasmInstance.exports.memory as WebAssembly.Memory || memory;
    this.funcTable = this.wasmInstance.exports.__indirect_function_table as WebAssembly.Table;

    // Call _initialize to run global constructors (static initialization)
    // This is required for WASM modules compiled with Emscripten
    const initializeFn = this.wasmInstance.exports._initialize as (() => void) | undefined;
    if (initializeFn) {
      initializeFn();
    }

    // Initialize the CLAP entry point
    await this.initializeClapEntry();
  }

  /**
   * Create the WebAssembly imports (host callbacks)
   */
  private createWasmImports(_memory: WebAssembly.Memory): WebAssembly.Imports {
    // WASI imports - minimal implementation
    const wasi_snapshot_preview1 = {
      proc_exit: (code: number) => {
        console.log("WASM proc_exit:", code);
      },
      fd_write: () => 0,
      fd_read: () => 0,
      fd_close: () => 0,
      fd_seek: () => 0,
      fd_fdstat_get: () => 0,
      environ_sizes_get: () => 0,
      environ_get: () => 0,
      clock_time_get: () => 0,
    };

    // Environment imports for the host callback table
    const env = {
      // Memory management - module will export its own table
      __indirect_function_table: new WebAssembly.Table({
        initial: 64,
        element: "anyfunc",
      }),

      // Host callbacks (called by plugin)
      host_get_extension: (
        _hostPtr: number,
        _extensionIdPtr: number
      ): number => {
        // We don't provide host extensions
        return 0;
      },
      host_request_restart: (_hostPtr: number): void => {
        console.log("Plugin requested restart");
      },
      host_request_process: (_hostPtr: number): void => {
        // Plugin wants to process
      },
      host_request_callback: (_hostPtr: number): void => {
        // Plugin wants main thread callback
      },
    };

    return { wasi_snapshot_preview1, env };
  }

  /**
   * Initialize the CLAP entry point and create the plugin
   */
  private async initializeClapEntry(): Promise<void> {
    if (!this.wasmInstance || !this.wasmMemory) {
      throw new Error("WASM not loaded");
    }

    const exports = this.wasmInstance.exports;
    const memory = this.wasmMemory;
    const malloc = exports.malloc as (size: number) => number;

    // Get clap_entry export
    const clapEntryPtr = (exports.clap_entry as WebAssembly.Global).value as number;
    if (!clapEntryPtr) {
      throw new Error("No clap_entry export found");
    }

    // Read clap_entry struct
    const view = new DataView(memory.buffer);
    const entryInitPtr = view.getUint32(clapEntryPtr + SIZEOF_CLAP_VERSION, true);
    const entryGetFactoryPtr = view.getUint32(
      clapEntryPtr + SIZEOF_CLAP_VERSION + 8,
      true
    );

    // Call entry.init(null)
    const funcTable = exports.__indirect_function_table as WebAssembly.Table;
    const initFn = funcTable.get(entryInitPtr) as (path: number) => boolean;
    if (!initFn(0)) {
      throw new Error("CLAP entry init failed");
    }

    // Allocate and write factory ID string
    const factoryIdBytes = new TextEncoder().encode(
      CLAP_PLUGIN_FACTORY_ID + "\0"
    );
    const factoryIdPtr = malloc(factoryIdBytes.length);
    new Uint8Array(memory.buffer, factoryIdPtr, factoryIdBytes.length).set(
      factoryIdBytes
    );

    // Call entry.get_factory(CLAP_PLUGIN_FACTORY_ID)
    const getFactoryFn = funcTable.get(entryGetFactoryPtr) as (
      id: number
    ) => number;
    const factoryPtr = getFactoryFn(factoryIdPtr);
    if (!factoryPtr) {
      throw new Error("Failed to get plugin factory");
    }

    // Read factory function pointers
    const getPluginCountPtr = view.getUint32(factoryPtr, true);
    const getPluginDescriptorPtr = view.getUint32(factoryPtr + 4, true);
    const createPluginPtr = view.getUint32(factoryPtr + 8, true);

    // Get plugin count
    const getPluginCountFn = funcTable.get(getPluginCountPtr) as (
      factory: number
    ) => number;
    const pluginCount = getPluginCountFn(factoryPtr);
    if (pluginCount === 0) {
      throw new Error("No plugins in factory");
    }

    // Get first plugin descriptor
    const getPluginDescriptorFn = funcTable.get(getPluginDescriptorPtr) as (
      factory: number,
      index: number
    ) => number;
    const descriptorPtr = getPluginDescriptorFn(factoryPtr, 0);
    if (!descriptorPtr) {
      throw new Error("Failed to get plugin descriptor");
    }

    // Parse descriptor
    this.descriptor = this.parsePluginDescriptor(descriptorPtr);

    // Create host struct in WASM memory
    this.hostPtr = this.createHostStruct(malloc);

    // Get plugin ID string pointer from descriptor
    const pluginIdPtr = view.getUint32(
      descriptorPtr + SIZEOF_CLAP_VERSION,
      true
    );

    // Create plugin instance
    const createPluginFn = funcTable.get(createPluginPtr) as (
      factory: number,
      host: number,
      pluginId: number
    ) => number;
    this.pluginPtr = createPluginFn(factoryPtr, this.hostPtr, pluginIdPtr);
    if (!this.pluginPtr) {
      throw new Error("Failed to create plugin instance");
    }

    // Call plugin.init()
    const pluginInitPtr = view.getUint32(this.pluginPtr + 8, true);
    const pluginInitFn = funcTable.get(pluginInitPtr) as (
      plugin: number
    ) => boolean;
    if (!pluginInitFn(this.pluginPtr)) {
      throw new Error("Plugin init failed");
    }

    // Store the process function index for worklet access
    // The clap_plugin struct has: clap_plugin_descriptor* desc, void* plugin_data, void* init, void* destroy, void* activate, void* deactivate, void* start_processing, void* stop_processing, void* reset, void* process
    // At offset 32 is the process function pointer (index into function table)
    this.pluginProcessFnIndex = view.getUint32(this.pluginPtr + 32, true);

    // Get plugin extensions
    const getExtensionPtr = view.getUint32(this.pluginPtr + 36, true);
    const getExtensionFn = funcTable.get(getExtensionPtr) as (
      plugin: number,
      id: number
    ) => number;

    // Get params extension
    const paramsIdBytes = new TextEncoder().encode(CLAP_EXT_PARAMS + "\0");
    const paramsIdPtr = malloc(paramsIdBytes.length);
    new Uint8Array(memory.buffer, paramsIdPtr, paramsIdBytes.length).set(
      paramsIdBytes
    );
    this.paramsExtPtr = getExtensionFn(this.pluginPtr, paramsIdPtr);

    // Get audio-ports extension
    const audioPortsIdBytes = new TextEncoder().encode(
      CLAP_EXT_AUDIO_PORTS + "\0"
    );
    const audioPortsIdPtr = malloc(audioPortsIdBytes.length);
    new Uint8Array(memory.buffer, audioPortsIdPtr, audioPortsIdBytes.length).set(
      audioPortsIdBytes
    );
    this.audioPortsExtPtr = getExtensionFn(this.pluginPtr, audioPortsIdPtr);

    // Get note-ports extension
    const notePortsIdBytes = new TextEncoder().encode(
      CLAP_EXT_NOTE_PORTS + "\0"
    );
    const notePortsIdPtr = malloc(notePortsIdBytes.length);
    new Uint8Array(memory.buffer, notePortsIdPtr, notePortsIdBytes.length).set(
      notePortsIdBytes
    );
    this.notePortsExtPtr = getExtensionFn(this.pluginPtr, notePortsIdPtr);

    // Get state extension
    const stateIdBytes = new TextEncoder().encode(CLAP_EXT_STATE + "\0");
    const stateIdPtr = malloc(stateIdBytes.length);
    new Uint8Array(memory.buffer, stateIdPtr, stateIdBytes.length).set(
      stateIdBytes
    );
    this.stateExtPtr = getExtensionFn(this.pluginPtr, stateIdPtr);

    // Query parameters
    if (this.paramsExtPtr) {
      this.queryParameters();
    }

    // Query audio ports
    if (this.audioPortsExtPtr) {
      this.queryAudioPorts();
    }

    // Query note ports
    if (this.notePortsExtPtr) {
      this.queryNotePorts();
    }
  }

  /**
   * Parse a plugin descriptor from WASM memory
   */
  private parsePluginDescriptor(ptr: number): WClapPluginDescriptor {
    if (!this.wasmMemory) throw new Error("No WASM memory");
    const view = new DataView(this.wasmMemory.buffer);

    // Skip clap_version (12 bytes)
    let offset = ptr + SIZEOF_CLAP_VERSION;

    const readString = (strPtr: number): string => {
      if (!strPtr) return "";
      const bytes = new Uint8Array(this.wasmMemory!.buffer, strPtr);
      let end = 0;
      while (bytes[end] !== 0 && end < 256) end++;
      return new TextDecoder().decode(bytes.subarray(0, end));
    };

    const idPtr = view.getUint32(offset, true);
    offset += 4;
    const namePtr = view.getUint32(offset, true);
    offset += 4;
    const vendorPtr = view.getUint32(offset, true);
    offset += 4;
    const urlPtr = view.getUint32(offset, true);
    offset += 4;
    view.getUint32(offset, true); // manual_url
    offset += 4;
    view.getUint32(offset, true); // support_url
    offset += 4;
    const versionPtr = view.getUint32(offset, true);
    offset += 4;
    const descriptionPtr = view.getUint32(offset, true);
    offset += 4;
    const featuresPtr = view.getUint32(offset, true);

    // Parse features array (null-terminated array of string pointers)
    const features: string[] = [];
    if (featuresPtr) {
      let featureOffset = 0;
      while (true) {
        const featureStrPtr = view.getUint32(
          featuresPtr + featureOffset * 4,
          true
        );
        if (!featureStrPtr) break;
        features.push(readString(featureStrPtr));
        featureOffset++;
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

  /**
   * Create the host struct in WASM memory
   */
  private createHostStruct(malloc: (size: number) => number): number {
    if (!this.wasmMemory) throw new Error("No WASM memory");

    const hostSize = SIZEOF_CLAP_HOST;
    const ptr = malloc(hostSize);
    const view = new DataView(this.wasmMemory.buffer);

    // Write clap_version
    let offset = ptr;
    view.setUint32(offset, CLAP_VERSION_MAJOR, true);
    offset += 4;
    view.setUint32(offset, CLAP_VERSION_MINOR, true);
    offset += 4;
    view.setUint32(offset, CLAP_VERSION_REVISION, true);
    offset += 4;

    // host_data (null)
    view.setUint32(offset, 0, true);
    offset += 4;

    // Allocate and write host name/vendor/url/version strings
    const nameBytes = new TextEncoder().encode("MPlug MCP App Host\0");
    const namePtr = malloc(nameBytes.length);
    new Uint8Array(this.wasmMemory.buffer, namePtr, nameBytes.length).set(
      nameBytes
    );
    view.setUint32(offset, namePtr, true);
    offset += 4;

    const vendorBytes = new TextEncoder().encode("MPlug\0");
    const vendorPtr = malloc(vendorBytes.length);
    new Uint8Array(this.wasmMemory.buffer, vendorPtr, vendorBytes.length).set(
      vendorBytes
    );
    view.setUint32(offset, vendorPtr, true);
    offset += 4;

    const urlBytes = new TextEncoder().encode("\0");
    const urlPtr = malloc(urlBytes.length);
    new Uint8Array(this.wasmMemory.buffer, urlPtr, urlBytes.length).set(
      urlBytes
    );
    view.setUint32(offset, urlPtr, true);
    offset += 4;

    const versionBytes = new TextEncoder().encode("1.0.0\0");
    const versionPtr = malloc(versionBytes.length);
    new Uint8Array(
      this.wasmMemory.buffer,
      versionPtr,
      versionBytes.length
    ).set(versionBytes);
    view.setUint32(offset, versionPtr, true);
    offset += 4;

    // Function pointers (these will be indices into the function table)
    // For now, set to 0 (null) - the plugin shouldn't call these
    view.setUint32(offset, 0, true); // get_extension
    offset += 4;
    view.setUint32(offset, 0, true); // request_restart
    offset += 4;
    view.setUint32(offset, 0, true); // request_process
    offset += 4;
    view.setUint32(offset, 0, true); // request_callback

    return ptr;
  }

  /**
   * Query and cache parameter information
   */
  private queryParameters(): void {
    if (!this.wasmInstance || !this.wasmMemory || !this.paramsExtPtr) return;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;
    const malloc = this.wasmInstance.exports.malloc as (size: number) => number;

    // Get count function
    const countPtr = view.getUint32(this.paramsExtPtr, true);
    const countFn = funcTable.get(countPtr) as (plugin: number) => number;
    const count = countFn(this.pluginPtr);

    // Get info function
    const getInfoPtr = view.getUint32(this.paramsExtPtr + 4, true);
    const getInfoFn = funcTable.get(getInfoPtr) as (
      plugin: number,
      index: number,
      info: number
    ) => boolean;

    // Allocate param_info struct
    const infoPtr = malloc(SIZEOF_CLAP_PARAM_INFO);

    this.parameters = [];
    for (let i = 0; i < count; i++) {
      if (getInfoFn(this.pluginPtr, i, infoPtr)) {
        const id = view.getUint32(infoPtr, true);
        const flags = view.getUint32(infoPtr + 4, true);
        // Skip cookie (4 bytes)
        const nameBytes = new Uint8Array(
          this.wasmMemory.buffer,
          infoPtr + 12,
          CLAP_NAME_SIZE
        );
        let nameEnd = 0;
        while (nameBytes[nameEnd] !== 0 && nameEnd < CLAP_NAME_SIZE) nameEnd++;
        const name = new TextDecoder().decode(nameBytes.subarray(0, nameEnd));
        // Skip module (256 bytes)
        const minValue = view.getFloat64(infoPtr + 12 + 256 + 256, true);
        const maxValue = view.getFloat64(infoPtr + 12 + 256 + 256 + 8, true);
        const defaultValue = view.getFloat64(
          infoPtr + 12 + 256 + 256 + 16,
          true
        );

        this.parameters.push({
          id,
          name,
          minValue,
          maxValue,
          defaultValue,
          flags,
          isStepped: (flags & (1 << 0)) !== 0,
          isHidden: (flags & (1 << 2)) !== 0,
          isReadOnly: (flags & (1 << 3)) !== 0,
          isAutomatable: (flags & (1 << 5)) !== 0,
        });
      }
    }
  }

  /**
   * Query audio port configuration
   */
  private queryAudioPorts(): void {
    if (!this.wasmInstance || !this.wasmMemory || !this.audioPortsExtPtr)
      return;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    // Get count function
    const countPtr = view.getUint32(this.audioPortsExtPtr, true);
    const countFn = funcTable.get(countPtr) as (
      plugin: number,
      isInput: number
    ) => number;

    const inputCount = countFn(this.pluginPtr, 1);
    const outputCount = countFn(this.pluginPtr, 0);

    // For now, assume stereo for both input and output
    this.inputChannelCount = inputCount > 0 ? 2 : 0;
    this.outputChannelCount = outputCount > 0 ? 2 : 0;
  }

  /**
   * Query note port configuration
   */
  private queryNotePorts(): void {
    if (!this.wasmInstance || !this.wasmMemory || !this.notePortsExtPtr) return;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    // Get count function
    const countPtr = view.getUint32(this.notePortsExtPtr, true);
    const countFn = funcTable.get(countPtr) as (
      plugin: number,
      isInput: number
    ) => number;

    this.hasNoteInput = countFn(this.pluginPtr, 1) > 0;
  }

  /**
   * Activate the plugin for processing
   */
  activate(sampleRate: number, maxBlockSize: number): boolean {
    if (!this.wasmInstance || !this.wasmMemory || !this.pluginPtr) return false;
    if (this.isActivated) return true;

    this.sampleRate = sampleRate;
    this.maxBlockSize = maxBlockSize;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;
    const malloc = this.wasmInstance.exports.malloc as (size: number) => number;

    // Call plugin.activate(sampleRate, 1, maxBlockSize)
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

    // Allocate audio buffers
    const bufferBytes = maxBlockSize * 4; // float32
    this.inputBufferPtr = malloc(bufferBytes * this.inputChannelCount);
    this.outputBufferPtr = malloc(bufferBytes * this.outputChannelCount);

    // Allocate channel pointer arrays
    this.inputChannelPtrsPtr = malloc(this.inputChannelCount * 4);
    this.outputChannelPtrsPtr = malloc(this.outputChannelCount * 4);

    // Set up channel pointers
    for (let i = 0; i < this.inputChannelCount; i++) {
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

    // Allocate clap_audio_buffer structs
    this.audioInputsPtr = malloc(SIZEOF_CLAP_AUDIO_BUFFER);
    this.audioOutputsPtr = malloc(SIZEOF_CLAP_AUDIO_BUFFER);

    // Set up input audio buffer
    view.setUint32(this.audioInputsPtr, this.inputChannelPtrsPtr, true); // data32
    view.setUint32(this.audioInputsPtr + 4, 0, true); // data64 (null)
    view.setUint32(this.audioInputsPtr + 8, this.inputChannelCount, true); // channel_count
    view.setUint32(this.audioInputsPtr + 12, 0, true); // latency
    view.setUint32(this.audioInputsPtr + 16, 0, true); // constant_mask

    // Set up output audio buffer
    view.setUint32(this.audioOutputsPtr, this.outputChannelPtrsPtr, true); // data32
    view.setUint32(this.audioOutputsPtr + 4, 0, true); // data64 (null)
    view.setUint32(this.audioOutputsPtr + 8, this.outputChannelCount, true); // channel_count
    view.setUint32(this.audioOutputsPtr + 12, 0, true); // latency
    view.setUint32(this.audioOutputsPtr + 16, 0, true); // constant_mask

    // Allocate event buffer (for param changes and MIDI)
    this.eventBufferPtr = malloc(
      64 * Math.max(SIZEOF_CLAP_EVENT_PARAM_VALUE, SIZEOF_CLAP_EVENT_NOTE)
    );

    // Allocate input/output events structs
    this.inputEventsPtr = malloc(SIZEOF_CLAP_INPUT_EVENTS);
    this.outputEventsPtr = malloc(SIZEOF_CLAP_OUTPUT_EVENTS);

    // Allocate process struct
    this.processPtr = malloc(SIZEOF_CLAP_PROCESS);

    this.isActivated = true;
    return true;
  }

  /**
   * Start audio processing
   */
  startProcessing(): boolean {
    if (!this.wasmInstance || !this.wasmMemory || !this.pluginPtr) return false;
    if (!this.isActivated || this.isProcessing) return this.isProcessing;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    const startProcessingPtr = view.getUint32(this.pluginPtr + 24, true);
    const startProcessingFn = funcTable.get(startProcessingPtr) as (
      plugin: number
    ) => boolean;

    this.isProcessing = startProcessingFn(this.pluginPtr);
    return this.isProcessing;
  }

  /**
   * Stop audio processing
   */
  stopProcessing(): void {
    if (
      !this.wasmInstance ||
      !this.wasmMemory ||
      !this.pluginPtr ||
      !this.isProcessing
    )
      return;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    const stopProcessingPtr = view.getUint32(this.pluginPtr + 28, true);
    const stopProcessingFn = funcTable.get(stopProcessingPtr) as (
      plugin: number
    ) => void;

    stopProcessingFn(this.pluginPtr);
    this.isProcessing = false;
  }

  /**
   * Deactivate the plugin
   */
  deactivate(): void {
    if (
      !this.wasmInstance ||
      !this.wasmMemory ||
      !this.pluginPtr ||
      !this.isActivated
    )
      return;

    if (this.isProcessing) {
      this.stopProcessing();
    }

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    const deactivatePtr = view.getUint32(this.pluginPtr + 20, true);
    const deactivateFn = funcTable.get(deactivatePtr) as (
      plugin: number
    ) => void;

    deactivateFn(this.pluginPtr);
    this.isActivated = false;
  }

  /**
   * Queue a parameter change (thread-safe)
   */
  setParameter(paramId: number, value: number): void {
    this.pendingParamChanges.push({ paramId, value });
  }

  /**
   * Queue a note on event
   */
  noteOn(channel: number, key: number, velocity: number): void {
    this.pendingNoteEvents.push({ type: "on", channel, key, velocity });
  }

  /**
   * Queue a note off event
   */
  noteOff(channel: number, key: number): void {
    this.pendingNoteEvents.push({ type: "off", channel, key, velocity: 0 });
  }

  /**
   * Process audio through the plugin
   * @param inputs Input channel data (Float32Array[])
   * @param outputs Output channel data (Float32Array[])
   * @param frameCount Number of frames to process
   */
  process(
    inputs: Float32Array[],
    outputs: Float32Array[],
    frameCount: number
  ): number {
    if (
      !this.wasmInstance ||
      !this.wasmMemory ||
      !this.pluginPtr ||
      !this.isProcessing
    ) {
      // Pass-through if not processing
      for (
        let ch = 0;
        ch < Math.min(inputs.length, outputs.length);
        ch++
      ) {
        outputs[ch].set(inputs[ch].subarray(0, frameCount));
      }
      return CLAP_PROCESS_CONTINUE;
    }

    const memory = this.wasmMemory;
    const view = new DataView(memory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    // Copy input audio to WASM memory
    for (let ch = 0; ch < Math.min(inputs.length, this.inputChannelCount); ch++) {
      const channelPtr = view.getUint32(this.inputChannelPtrsPtr + ch * 4, true);
      const wasmBuffer = new Float32Array(
        memory.buffer,
        channelPtr,
        frameCount
      );
      wasmBuffer.set(inputs[ch].subarray(0, frameCount));
    }

    // Build input events
    this.eventCount = 0;
    let eventOffset = 0;

    // Add pending parameter changes
    for (const change of this.pendingParamChanges) {
      this.writeParamValueEvent(eventOffset, change.paramId, change.value);
      eventOffset += SIZEOF_CLAP_EVENT_PARAM_VALUE;
      this.eventCount++;
    }
    this.pendingParamChanges = [];

    // Add pending note events
    for (const note of this.pendingNoteEvents) {
      this.writeNoteEvent(eventOffset, note);
      eventOffset += SIZEOF_CLAP_EVENT_NOTE;
      this.eventCount++;
    }
    this.pendingNoteEvents = [];

    // Set up input events struct (using inline function pointers)
    // For simplicity, we'll set the event count and provide a simple getter
    view.setUint32(this.inputEventsPtr, this.eventCount, true); // Store count at first position

    // Set up process struct
    let processOffset = this.processPtr;
    view.setBigInt64(processOffset, BigInt(-1), true); // steady_time
    processOffset += 8;
    view.setUint32(processOffset, frameCount, true); // frames_count
    processOffset += 4;
    view.setUint32(processOffset, 0, true); // transport (null)
    processOffset += 4;
    view.setUint32(
      processOffset,
      this.inputChannelCount > 0 ? this.audioInputsPtr : 0,
      true
    ); // audio_inputs
    processOffset += 4;
    view.setUint32(processOffset, this.audioOutputsPtr, true); // audio_outputs
    processOffset += 4;
    view.setUint32(
      processOffset,
      this.inputChannelCount > 0 ? 1 : 0,
      true
    ); // audio_inputs_count
    processOffset += 4;
    view.setUint32(processOffset, 1, true); // audio_outputs_count
    processOffset += 4;
    view.setUint32(
      processOffset,
      this.eventCount > 0 ? this.inputEventsPtr : 0,
      true
    ); // in_events
    processOffset += 4;
    view.setUint32(processOffset, 0, true); // out_events (null for now)

    // Call plugin.process()
    const processPtr = view.getUint32(this.pluginPtr + 32, true);
    const processFn = funcTable.get(processPtr) as (
      plugin: number,
      process: number
    ) => number;

    const status = processFn(this.pluginPtr, this.processPtr);

    // Copy output audio from WASM memory
    for (
      let ch = 0;
      ch < Math.min(outputs.length, this.outputChannelCount);
      ch++
    ) {
      const channelPtr = view.getUint32(
        this.outputChannelPtrsPtr + ch * 4,
        true
      );
      const wasmBuffer = new Float32Array(
        memory.buffer,
        channelPtr,
        frameCount
      );
      outputs[ch].set(wasmBuffer);
    }

    return status;
  }

  /**
   * Write a parameter value event to the event buffer
   */
  private writeParamValueEvent(
    offset: number,
    paramId: number,
    value: number
  ): void {
    if (!this.wasmMemory) return;
    const view = new DataView(this.wasmMemory.buffer);
    const ptr = this.eventBufferPtr + offset;

    // Event header
    view.setUint32(ptr, SIZEOF_CLAP_EVENT_PARAM_VALUE, true); // size
    view.setUint32(ptr + 4, 0, true); // time
    view.setUint16(ptr + 8, CLAP_CORE_EVENT_SPACE_ID, true); // space_id
    view.setUint16(ptr + 10, CLAP_EVENT_PARAM_VALUE, true); // type
    view.setUint32(ptr + 12, 0, true); // flags

    // Param value specific
    view.setUint32(ptr + 16, paramId, true); // param_id
    view.setUint32(ptr + 20, 0, true); // cookie (null)
    view.setInt32(ptr + 24, -1, true); // note_id
    view.setInt16(ptr + 28, -1, true); // port_index
    view.setInt16(ptr + 30, -1, true); // channel
    view.setInt16(ptr + 32, -1, true); // key
    view.setFloat64(ptr + 34, value, true); // value (Note: might need alignment fix)
  }

  /**
   * Write a note event to the event buffer
   */
  private writeNoteEvent(offset: number, note: PendingNoteEvent): void {
    if (!this.wasmMemory) return;
    const view = new DataView(this.wasmMemory.buffer);
    const ptr = this.eventBufferPtr + offset;

    // Event header
    view.setUint32(ptr, SIZEOF_CLAP_EVENT_NOTE, true); // size
    view.setUint32(ptr + 4, 0, true); // time
    view.setUint16(ptr + 8, CLAP_CORE_EVENT_SPACE_ID, true); // space_id
    view.setUint16(
      ptr + 10,
      note.type === "on" ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF,
      true
    ); // type
    view.setUint32(ptr + 12, 0, true); // flags

    // Note specific
    view.setInt32(ptr + 16, -1, true); // note_id
    view.setInt16(ptr + 20, 0, true); // port_index
    view.setInt16(ptr + 22, note.channel, true); // channel
    view.setInt16(ptr + 24, note.key, true); // key
    view.setFloat64(ptr + 26, note.velocity, true); // velocity (Note: alignment)
  }

  /**
   * Get current parameter value
   */
  getParameterValue(paramId: number): number | null {
    if (!this.wasmInstance || !this.wasmMemory || !this.paramsExtPtr)
      return null;

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;
    const malloc = this.wasmInstance.exports.malloc as (size: number) => number;

    const getValuePtr = view.getUint32(this.paramsExtPtr + 8, true);
    const getValueFn = funcTable.get(getValuePtr) as (
      plugin: number,
      paramId: number,
      outValue: number
    ) => boolean;

    const valuePtr = malloc(8);
    if (getValueFn(this.pluginPtr, paramId, valuePtr)) {
      return view.getFloat64(valuePtr, true);
    }
    return null;
  }

  /**
   * Get all parameter values
   */
  getAllParameterValues(): Map<number, number> {
    const values = new Map<number, number>();
    for (const param of this.parameters) {
      const value = this.getParameterValue(param.id);
      if (value !== null) {
        values.set(param.id, value);
      }
    }
    return values;
  }

  // Getters
  getDescriptor(): WClapPluginDescriptor | null {
    return this.descriptor;
  }

  getParameters(): WClapParameterInfo[] {
    return this.parameters;
  }

  getInputChannelCount(): number {
    return this.inputChannelCount;
  }

  getOutputChannelCount(): number {
    return this.outputChannelCount;
  }

  hasNoteInputPort(): boolean {
    return this.hasNoteInput;
  }

  isPluginActivated(): boolean {
    return this.isActivated;
  }

  isPluginProcessing(): boolean {
    return this.isProcessing;
  }

  getSampleRate(): number {
    return this.sampleRate;
  }

  getMaxBlockSize(): number {
    return this.maxBlockSize;
  }

  /**
   * Get state for AudioWorklet shared memory processing.
   *
   * The worklet receives pre-configured pointers and shared memory,
   * so it only needs to handle the real-time audio processing loop
   * without any WASM initialization.
   *
   * Must be called after activate() and startProcessing().
   */
  getWorkletState(): WorkletState | null {
    if (!this.wasmMemory || !this.isActivated || !this.pluginPtr) {
      return null;
    }

    // Check if memory is shared
    const buffer = this.wasmMemory.buffer;
    if (!(buffer instanceof SharedArrayBuffer)) {
      console.warn("WASM memory is not shared - AudioWorklet cannot access it directly");
      // Return state anyway - the worklet can fall back to message passing
    }

    // Serialize the function table for worklet access
    // The worklet will need to call functions from the table
    // Since WebAssembly.Table isn't transferable, we'll use a different approach:
    // The worklet will access the exported functions via the instance

    return {
      memory: this.wasmMemory,
      // We pass the memory buffer directly - if it's a SharedArrayBuffer, worklet can access it
      funcTableBuffer: buffer instanceof SharedArrayBuffer ? buffer : new SharedArrayBuffer(0),
      pluginPtr: this.pluginPtr,
      processPtr: this.processPtr,
      pluginProcessFnIndex: this.pluginProcessFnIndex,
      inputBufferPtr: this.inputBufferPtr,
      outputBufferPtr: this.outputBufferPtr,
      inputChannelPtrsPtr: this.inputChannelPtrsPtr,
      outputChannelPtrsPtr: this.outputChannelPtrsPtr,
      audioInputsPtr: this.audioInputsPtr,
      audioOutputsPtr: this.audioOutputsPtr,
      eventBufferPtr: this.eventBufferPtr,
      inputEventsPtr: this.inputEventsPtr,
      inputChannelCount: this.inputChannelCount,
      outputChannelCount: this.outputChannelCount,
      maxBlockSize: this.maxBlockSize,
    };
  }

  /**
   * Get the WebAssembly memory for direct access (e.g., for syncing with worklet)
   */
  getWasmMemory(): WebAssembly.Memory | null {
    return this.wasmMemory;
  }

  /**
   * Destroy the plugin and free resources
   */
  destroy(): void {
    if (!this.wasmInstance || !this.wasmMemory || !this.pluginPtr) return;

    if (this.isActivated) {
      this.deactivate();
    }

    const view = new DataView(this.wasmMemory.buffer);
    const funcTable = this.wasmInstance.exports
      .__indirect_function_table as WebAssembly.Table;

    const destroyPtr = view.getUint32(this.pluginPtr + 12, true);
    const destroyFn = funcTable.get(destroyPtr) as (plugin: number) => void;

    destroyFn(this.pluginPtr);
    this.pluginPtr = 0;
  }
}
