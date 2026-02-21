# Profiling DSP audio plugin code on macOS with xctrace and CLI tools

**An AI coding agent can fully automate DSP performance profiling on macOS** by combining `xctrace` (Apple's Instruments CLI), inline timing with `mach_absolute_time`, and structured XML parsing of trace exports. The key insight: sampling profilers like Time Profiler reveal *average* hotspots, but real-time audio demands measuring *worst-case* execution per buffer — so the optimal workflow pairs xctrace sampling with a custom benchmark harness that tracks per-buffer timing percentiles. This document provides the complete skill an AI agent needs to build, profile, parse, and report on DSP code performance.

---

## The xctrace command-line interface

`xctrace` replaced the deprecated `instruments` CLI in **Xcode 12 (2020)** and is the only supported command-line interface to Apple Instruments. It requires a full Xcode installation (not just Command Line Tools). The three essential subcommands are `record`, `export`, and `list`.

### Recording traces

The fundamental recording pattern launches a binary under a profiling template:

```bash
xcrun xctrace record \
  --template 'Time Profiler' \
  --output profile.trace \
  --no-prompt \
  --target-stdout - \
  --launch -- ./dsp_benchmark --iterations 100000
```

Key flags for `record`:

- **`--template 'Time Profiler'`** — selects the profiling template. Other critical templates: `'CPU Profiler'`, `'Allocations'`, `'System Trace'`, `'Logging'` (for signposts)
- **`--launch -- ./binary args`** — must be the *last* flag; launches and profiles the binary
- **`--attach PID`** or **`--attach 'ProcessName'`** — attach to a running process instead
- **`--time-limit 10s`** — auto-stop after duration (supports `ms`, `s`, `m`, `h`)
- **`--output path.trace`** — output location (`.trace` is actually a directory bundle)
- **`--no-prompt`** — skip privacy dialogs, essential for automation
- **`--all-processes`** — record system-wide, useful when profiling a plugin inside a host
- **`--target-stdout -`** — forward the profiled process's stdout to the terminal

To list available templates: `xcrun xctrace list templates`. The most relevant templates for DSP work are **Time Profiler** (CPU sampling at ~1ms intervals), **CPU Profiler** (newer equivalent), **Counters** (hardware performance counters for cache misses and IPC), and **Logging** (captures os_signpost data).

### Permissions on Apple Silicon

If profiling fails with permission errors, the target binary needs the `com.apple.security.get-task-allow` entitlement:

```bash
cat > debug.entitlements << 'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN"
  "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>com.apple.security.get-task-allow</key>
  <true/>
</dict>
</plist>
EOF
codesign -s - --entitlements debug.entitlements --force ./dsp_benchmark
```

### Exporting and parsing trace data

Export produces **XML only** (no JSON option). The workflow is: first export the table of contents, then query specific tables with XPath.

```bash
# Step 1: See what data is in the trace
xcrun xctrace export --input profile.trace --toc

# Step 2: Export Time Profiler samples (Xcode 14.3+ gives symbolicated backtraces)
xcrun xctrace export \
  --input profile.trace \
  --output profile_data.xml \
  --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]'
```

**Critical version note:** Before Xcode 14.3, the schema was `"time-sample"` and exported only raw memory addresses. **Starting with Xcode 14.3**, `schema="time-profile"` exports fully symbolicated backtraces with `<frame name="functionName">` elements. Always use Xcode 14.3+ for automation.

The exported XML structure looks like this:

```xml
<row>
  <sample-time id="177" fmt="00:00.411.046">411046250</sample-time>
  <thread id="54" fmt="main 0x627b (MyApp, pid: 3221)">
    <tid id="55" fmt="0x627b">25211</tid>
    <process ref="40"/>
  </thread>
  <weight ref="173"/>
  <backtrace id="182">
    <frame id="183" name="processBlock" addr="0x100003a40">...</frame>
    <frame id="185" name="applyFilter" addr="0x100004b20">...</frame>
    <frame id="186" name="main" addr="0x100001200">...</frame>
  </backtrace>
</row>
```

The XML uses a **deduplication scheme**: first occurrences have `id="N"` with full data, subsequent occurrences use `ref="N"` pointing back to the original. A parser must resolve these references. The export provides **raw per-sample rows, not an aggregated call tree** — the agent must aggregate backtraces itself to build a call tree and identify hotspots by counting how many samples include each function.

---

## Building a DSP test harness for profiling

The most effective approach is a **standalone command-line benchmark** that runs the DSP `processBlock` in a tight loop. This isolates the processing code from DAW overhead and gives clean profiling data.

```cpp
#include <chrono>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <mach/mach_time.h>
#include "YourAudioProcessor.h"

int main() {
    const double sampleRate = 44100.0;
    const int bufferSize = 128;
    const int numChannels = 2;
    const int numIterations = 100000;
    
    // Initialize timing
    mach_timebase_info_data_t timebase;
    mach_timebase_info(&timebase);
    
    // Instantiate and prepare processor
    YourAudioProcessor processor;
    processor.prepareToPlay(sampleRate, bufferSize);
    
    // Generate test signal (white noise exercises all code paths)
    std::vector<float> inputData(numChannels * bufferSize);
    for (auto& s : inputData)
        s = ((float)rand() / RAND_MAX) * 2.0f - 1.0f;
    
    // Warm up caches — critical for stable measurements
    for (int i = 0; i < 1000; ++i) {
        std::vector<float> warmup(inputData);
        processor.processBlock(warmup.data(), numChannels, bufferSize);
    }
    
    // Collect per-buffer timings
    std::vector<double> timings(numIterations);
    
    for (int i = 0; i < numIterations; ++i) {
        std::vector<float> workBuf(inputData);
        
        uint64_t start = mach_absolute_time();
        processor.processBlock(workBuf.data(), numChannels, bufferSize);
        uint64_t end = mach_absolute_time();
        
        uint64_t elapsed = (end - start) * timebase.numer / timebase.denom;
        timings[i] = elapsed / 1000.0; // microseconds
    }
    
    // Calculate statistics
    double budgetUs = (bufferSize / sampleRate) * 1e6;
    std::sort(timings.begin(), timings.end());
    double avg = 0; for (auto t : timings) avg += t; avg /= numIterations;
    
    printf("Buffer: %d samples @ %.0f Hz = %.1f µs budget\n",
           bufferSize, sampleRate, budgetUs);
    printf("Average: %.1f µs (%.1f%% CPU)\n", avg, avg / budgetUs * 100);
    printf("Median:  %.1f µs\n", timings[numIterations / 2]);
    printf("P95:     %.1f µs\n", timings[(int)(numIterations * 0.95)]);
    printf("P99:     %.1f µs\n", timings[(int)(numIterations * 0.99)]);
    printf("Max:     %.1f µs (%.1f%% CPU)\n",
           timings.back(), timings.back() / budgetUs * 100);
    
    return 0;
}
```

**The budget calculation is the central metric for real-time audio.** At 128 samples and 44.1 kHz, the processing budget is **2.9 ms**. If even a single buffer exceeds this, the user hears a glitch. The table below shows budgets at common configurations:

| Buffer size | Sample rate | Budget |
|---|---|---|
| 64 samples | 44.1 kHz | **1.45 ms** |
| 128 samples | 44.1 kHz | **2.90 ms** |
| 256 samples | 44.1 kHz | **5.80 ms** |
| 512 samples | 44.1 kHz | **11.6 ms** |
| 128 samples | 96 kHz | **1.33 ms** |

**Always report P99 and maximum times, not averages.** Average-based sampling profilers hide the outliers that cause audible glitches. Test with multiple input signals: white noise (exercises all code paths), silence (reveals denormal issues that cause 10–100x CPU spikes), and impulses (stresses reverbs and delays).

---

## Instrumenting DSP code with os_signpost and Mach time

### os_signpost for Instruments integration

`os_signpost` marks precise intervals in your code that appear as colored bars in Instruments' timeline. The C/C++ API works directly in audio plugin code:

```c
#include <os/log.h>
#include <os/signpost.h>

// Create once at initialization
static os_log_t g_audio_log;
void init_profiling(void) {
    g_audio_log = os_log_create("com.yourcompany.plugin",
                                 OS_LOG_CATEGORY_POINTS_OF_INTEREST);
}

void processBlock(float** buffer, int numSamples) {
    os_signpost_id_t spid = os_signpost_id_generate(g_audio_log);
    os_signpost_interval_begin(g_audio_log, spid, "processBlock",
                               "samples=%d", numSamples);
    
    // ... DSP processing ...
    
    os_signpost_interval_end(g_audio_log, spid, "processBlock");
}
```

Signpost overhead is **sub-microsecond when not recording** (Points of Interest category). Use `OS_LOG_CATEGORY_DYNAMIC_TRACING` for more expensive instrumentation that only activates when Instruments is explicitly recording. Record with the **Logging** template in xctrace, then export the signpost data alongside Time Profiler samples.

### mach_absolute_time for inline timing

For the tightest possible inline measurement — ideal for the benchmark harness — use `mach_absolute_time()`:

```c
#include <mach/mach_time.h>

static mach_timebase_info_data_t s_timebase;
void init_timing(void) { mach_timebase_info(&s_timebase); }

static inline uint64_t ticks_to_ns(uint64_t ticks) {
    return ticks * s_timebase.numer / s_timebase.denom;
}
```

**On Apple Silicon, ticks are not nanoseconds** — the timebase ratio can be ~41.67 ns/tick. Always convert with `mach_timebase_info`. The modern alternative `clock_gettime_nsec_np(CLOCK_UPTIME_RAW)` returns nanoseconds directly on macOS 10.12+.

---

## Alternative CLI profiling tools worth knowing

Beyond xctrace, several macOS CLI tools serve specific profiling needs:

**`sample`** is the simplest profiling tool on macOS. It suspends a process at 1ms intervals, records call stacks, and produces a text call tree. It works without Xcode and requires no special setup:

```bash
sample MyAudioApp 10 -file ~/dsp_profile.txt
```

The output is a condensed call tree with sample counts per function. The tool `flamegraph-sample` can convert this output to flamegraph format. However, `sample` has no export-friendly structured format, making it less suitable for automated parsing than xctrace.

**Tracy Profiler** is the strongest third-party option for real-time audio work. It provides nanosecond-resolution instrumented profiling with a client/server architecture — instrument your C++ code with `ZoneScoped` macros (~50 ns overhead per zone), and Tracy's GUI displays per-frame/per-buffer timing with worst-case detection:

```cpp
#include <tracy/Tracy.hpp>
void processBlock(float* buffer, int numSamples) {
    ZoneScoped;
    // DSP code here
    FrameMark;
}
```

Install via `brew install tracy`. Tracy excels at visualizing *every single audio callback* on a timeline, making outlier detection straightforward.

**`dtrace` is largely impractical on modern macOS** due to SIP restrictions. Even with SIP partially disabled (`csrutil enable --without dtrace`), system binaries remain untraceable, and DTrace can freeze on Apple Silicon after sleep/wake cycles. Use xctrace or Tracy instead.

**`powermetrics`** detects thermal throttling that can invalidate benchmark results:

```bash
sudo powermetrics --samplers cpu_power -i 100 -n 50
```

Apple Silicon Macs can throttle P-core frequencies from ~4.5 GHz down to ~1.2 GHz under thermal pressure. Run `powermetrics` alongside DSP benchmarks to verify stable clock speeds.

**`samply`** is an open-source sampling profiler that uses Firefox Profiler as its UI, providing flame graphs and call trees viewable in a browser. Install with Homebrew and run `samply record ./dsp_benchmark`. Its output format (JSON-based Firefox Profiler format) is more parseable than xctrace XML for some use cases.

---

## MCP servers and the tooling ecosystem

The MCP ecosystem for performance profiling is nascent but growing. **XcodeTraceMCP** (github.com/jamesrochabrun/XcodeTraceMCP) is the most directly relevant tool — a TypeScript MCP server that parses Time Profiler traces from xctrace XML exports and exposes `analyze_trace`, `compare_traces`, `list_templates`, and `check_xctrace` as MCP tools. It reached MVP status in November 2025 but has only 2 GitHub stars and would need extension for DSP-specific analysis (real-time thread detection, audio callback timing, budget calculations).

Two other early-stage MCP servers exist: **xctools-mcp-server** (Python, wraps `xcrun`/`xctrace` commands) and **MCPXcode** (Python, bridges Xcode and AI tools). Both are largely incomplete. The **perfetto-mcp** server (69 stars, Apache-2.0) demonstrates the best architectural pattern: converting natural-language queries into SQL against Perfetto trace databases. This approach — structured query language over trace data — would be ideal for a DSP-focused MCP server.

Non-MCP tools worth incorporating into an automated pipeline include **XCTraceRunner** (Python, automates xctrace record/export/parse), **instrumentsToPprof** (Google, converts Instruments output to pprof format), and **Brendan Gregg's FlameGraph** toolkit (includes `stackcollapse-instruments.pl` for converting Instruments output to folded stacks).

For JUCE-based audio plugins specifically, **melatonin_perfetto** (github.com/sudara/melatonin_perfetto) wraps Google's Perfetto tracing as a JUCE module with zero-overhead macros (`TRACE_DSP()`) that compile out when disabled. It records absolute timings for every audio callback, making worst-case detection trivial via the Perfetto web UI.

---

## Automating the full workflow for an AI agent

An AI agent running in a terminal can orchestrate the entire profiling pipeline with this sequence:

**Step 1 — Build the benchmark.** Compile the DSP code as a standalone CLI binary with debug symbols and optimizations enabled (`-O2 -g -fno-omit-frame-pointer`). Sign with `get-task-allow` entitlement on Apple Silicon.

```bash
clang++ -O2 -g -fno-omit-frame-pointer -o dsp_benchmark benchmark.cpp -framework CoreFoundation
codesign -s - --entitlements debug.entitlements --force ./dsp_benchmark
```

**Step 2 — Run the benchmark with inline timing.** Execute the binary first *without* xctrace to collect per-buffer timing statistics (P95, P99, max). This captures worst-case data that sampling profilers miss.

```bash
./dsp_benchmark --iterations 100000 --buffer-size 128 --sample-rate 44100
```

**Step 3 — Record a Time Profiler trace.** Run under xctrace to identify which functions consume the most CPU:

```bash
xcrun xctrace record \
  --template 'Time Profiler' \
  --output /tmp/dsp_profile.trace \
  --no-prompt \
  --target-stdout - \
  --launch -- ./dsp_benchmark --iterations 100000
```

**Step 4 — Export trace to XML.** Extract symbolicated backtrace data:

```bash
xcrun xctrace export \
  --input /tmp/dsp_profile.trace \
  --output /tmp/profile_export.xml \
  --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]'
```

**Step 5 — Parse XML and build a call tree.** The agent should parse the XML, resolve `id`/`ref` deduplications, aggregate backtraces by counting samples per function, and compute each function's percentage of total samples. A Python script handles this efficiently:

```python
import xml.etree.ElementTree as ET
from collections import Counter

tree = ET.parse('/tmp/profile_export.xml')
root = tree.getroot()

# Resolve id/ref deduplication
nodes_by_id = {}
for elem in root.iter():
    if 'id' in elem.attrib:
        nodes_by_id[elem.attrib['id']] = elem

# Count samples per function (leaf frame = self time)
leaf_counts = Counter()
total_counts = Counter()
total_samples = 0

for row in root.iter('row'):
    bt = row.find('.//backtrace')
    if bt is None:
        continue
    total_samples += 1
    frames = list(bt.iter('frame'))
    seen = set()
    for i, frame in enumerate(frames):
        ref = frame.attrib.get('ref')
        if ref and ref in nodes_by_id:
            frame = nodes_by_id[ref]
        name = frame.attrib.get('name', 'unknown')
        if i == 0:
            leaf_counts[name] += 1
        if name not in seen:
            total_counts[name] += 1
            seen.add(name)

print(f"Total samples: {total_samples}\n")
print("Top functions by self time:")
for func, count in leaf_counts.most_common(20):
    pct = count / total_samples * 100
    print(f"  {pct:5.1f}%  ({count:6d} samples)  {func}")
```

**Step 6 — Report findings.** The agent should output a structured report containing:

- **Budget analysis**: processing time vs. real-time budget at specified buffer size/sample rate
- **Percentile timing**: average, median, P95, P99, P99.9, and maximum per-buffer times
- **Top functions by self time**: the 10–20 functions consuming the most CPU samples
- **Top functions by total time**: functions appearing most frequently anywhere in call stacks
- **Hot call paths**: the 5–10 most common full backtrace sequences
- **Optimization suggestions**: based on identified hotspots (e.g., "function X accounts for 35% of self time — consider SIMD vectorization")

The most agent-friendly output format is **structured JSON** with these sections, enabling downstream tools to consume the results programmatically. For human readability, render as Markdown with tables showing function names, sample counts, and percentages.

### Recommended format for agent consumption

```json
{
  "budget": {
    "buffer_size": 128,
    "sample_rate": 44100,
    "budget_us": 2902,
    "avg_us": 850,
    "p99_us": 1200,
    "max_us": 1850,
    "cpu_percent_avg": 29.3,
    "cpu_percent_max": 63.7,
    "passes_realtime": true
  },
  "hot_functions": [
    {"name": "applyBiquadFilter", "self_pct": 34.2, "total_pct": 34.2, "samples": 8550},
    {"name": "processReverb", "self_pct": 18.7, "total_pct": 52.1, "samples": 4675}
  ],
  "hot_paths": [
    {"path": ["main", "runBenchmark", "processBlock", "applyBiquadFilter"], "samples": 8550}
  ]
}
```

## Conclusion

The complete profiling skill combines three complementary techniques. **Inline timing** with `mach_absolute_time` captures the per-buffer percentile data that matters most for real-time audio — a single buffer exceeding the deadline causes an audible glitch, and sampling profilers hide these outliers in averages. **xctrace with Time Profiler** reveals which functions to optimize by sampling call stacks at millisecond intervals and exporting symbolicated backtraces as XML. **os_signpost or Tracy instrumentation** provides the timeline view showing every callback's duration in sequence.

The automation pipeline is fully scriptable: build → run inline benchmark → record xctrace → export XML → parse and aggregate → report. The XcodeTraceMCP project provides a starting point for MCP integration, though a DSP-specific server would need to add real-time budget analysis, audio thread detection, and worst-case timing checks. For JUCE projects, melatonin_perfetto offers the most audio-aware profiling with zero-overhead macros and Perfetto's timeline visualization. The key principle throughout: **profile in Release mode, report maximums not averages, test at your smallest supported buffer size, and always check for denormal-induced CPU spikes with silent input.**