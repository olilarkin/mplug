---
name: profile-dsp
description: Use this skill to benchmark DSP performance and profile audio plugins using the CLI --benchmark mode and xctrace Time Profiler.
---

# DSP Profiling Skill

Measure DSP performance with per-buffer timing stats and optional deep profiling via xctrace.

## Quick Start

```bash
# Build with optimizations + debug symbols
cmake --preset relwithdebinfo && cmake --build --preset relwithdebinfo --target MPlugGainCli

# Run benchmark
./build/relwithdebinfo/out/MPlugGainCli --benchmark
```

**IMPORTANT: Never benchmark debug builds.** Always use `relwithdebinfo` (or `release`). Debug builds disable compiler optimizations, inlining, and auto-vectorization, producing numbers that are 2-6x slower than real-world performance. Results from debug builds are meaningless and misleading — they measure overhead that doesn't exist in production.

## Benchmark Options

| Flag | Default | Description |
|------|---------|-------------|
| `--benchmark` | | Run the benchmark (required) |
| `--iterations <n>` | 100000 | Number of timed process() calls |
| `--warmup <n>` | 1000 | Untimed warmup iterations |
| `--signal <type>` | noise | Input signal: `noise`, `silence`, `impulse` |
| `--json` | | Output results as JSON |
| `--block-size <n>` | 512 | Buffer size in samples |
| `--sample-rate <n>` | 48000 | Sample rate in Hz |
| `--param <idx>=<val>` | | Set parameter before benchmark (repeatable) |

## Output Examples

### Text (default)

```
Benchmark: MPlug Gain
Signal: noise, In: 2 ch, Out: 2 ch, Buffer: 128 @ 44100 Hz
Iterations: 100000 (warmup: 1000)
Budget: 2902 us per buffer

  Average:    45.2 us  (  1.6% CPU)
  Median:     43.8 us  (  1.5% CPU)
  P95:        52.1 us  (  1.8% CPU)
  P99:        68.3 us  (  2.4% CPU)
  Max:       142.7 us  (  4.9% CPU)
```

### JSON (`--json`)

```json
{
  "plugin": "MPlug Gain",
  "signal": "noise",
  "input_channels": 2,
  "output_channels": 2,
  "buffer_size": 128,
  "sample_rate": 44100,
  "iterations": 100000,
  "warmup": 1000,
  "budget_us": 2902,
  "timings": { "avg_us": 45.2, "median_us": 43.8, "p95_us": 52.1, "p99_us": 68.3, "max_us": 142.7 },
  "cpu_percent": { "avg": 1.6, "median": 1.5, "p95": 1.8, "p99": 2.4, "max": 4.9 }
}
```

## Deep Profiling (macOS)

When you need to find *where* time is spent, use the `sample` command to capture stack traces from a running benchmark.

### Using `sample` (recommended)

```bash
# Launch a long benchmark in the background, sample it, then wait
./build/relwithdebinfo/out/MPlugStressCli --param 0=3 --param 1=256 --benchmark --iterations 200000 &
PID=$!
sleep 1
sample $PID 3 -f /tmp/dsp-sample.txt
wait $PID
```

The output file contains:
- **Call graph**: hierarchical view of where time is spent, with source file and line numbers
- **Sort by top of stack**: flat list of the heaviest leaf functions — the most actionable section

Example output (OscBank algorithm, 256 stages):
```
Sort by top of stack, same collapsed (when >= 5):
        sinf  (in libsystem_m.dylib)        1998
        DYLD-STUB$$sinf  (in MPlugStressCli)        193
        MPlugStress::process(...)  (in MPlugStressCli)        177
```
This immediately tells you 84% of time is in `sinf` — the optimization target is clear.

### Using xctrace (for Instruments GUI)

If you need the full Instruments UI for visual analysis:

```bash
xcrun xctrace record \
  --template 'Time Profiler' \
  --output /tmp/dsp.trace \
  --no-prompt \
  --target-stdout - \
  --launch -- ./build/relwithdebinfo/out/MPlugGainCli --benchmark --iterations 50000
```

Then open `/tmp/dsp.trace` in Instruments for interactive flame graphs and call trees. Note: `xctrace export` to XML may produce empty results due to deferred recording mode — use Instruments.app or `sample` instead for automated analysis.

## Interpreting Results

### CPU Budget Reference

| Buffer Size | @ 44.1 kHz | @ 48 kHz | @ 96 kHz |
|-------------|-----------|----------|----------|
| 64 | 1451 us | 1333 us | 667 us |
| 128 | 2902 us | 2667 us | 1333 us |
| 256 | 5805 us | 5333 us | 2667 us |
| 512 | 11610 us | 10667 us | 5333 us |

### What to Look For

- **Report P99 and max**, not averages. A plugin that's fast on average but spikes at P99 will cause glitches.
- **Test with `--signal silence`** to detect denormal number issues. If silence is significantly slower than noise, you likely have denormal stalls in feedback paths or filters.
- **Before/after comparison**: Run `--json` before and after a change, then compare the P99 values.
- **Multiple buffer sizes**: Test with `--block-size 64` (worst case for per-block overhead) and `--block-size 512` (typical).

## Troubleshooting

- **xctrace permission denied on Apple Silicon**: Run `DevToolsSecurity -enable` or grant Terminal/IDE the Developer Tools entitlement in System Settings > Privacy & Security.
- **xctrace export returns empty data**: This happens when recording uses deferred mode. Use `sample` for automated stack trace analysis, or open the `.trace` file in Instruments.app for interactive analysis.
- **Results seem too fast**: Make sure you're using `relwithdebinfo` (not `debug`).
- **Results vary wildly**: Close other applications, disable Turbo Boost if possible, increase `--iterations`. The benchmark uses fixed-seed noise for reproducibility.
- **sample requires enough iterations**: Use `--iterations 200000` or higher so the benchmark runs long enough for `sample` to capture meaningful data (at least 3 seconds of runtime).
