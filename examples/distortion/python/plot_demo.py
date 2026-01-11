#!/usr/bin/env python3
"""
MPlug Distortion Plugin - Visualization Demo

This script demonstrates using the mplug Python bindings to:
1. Load and configure the distortion plugin
2. Process audio signals with different algorithms
3. Visualize distortion transfer functions and waveforms

Usage:
    python plot_demo.py

Requirements:
    pip install numpy matplotlib

The script expects the mplugdistortion module to be built and available.
"""

import sys
import os

# Try to find the module in the build directory
build_paths = [
    os.path.join(os.path.dirname(__file__), '..', '..', '..', 'build', 'debug', 'out', 'python'),
    os.path.join(os.path.dirname(__file__), '..', '..', '..', 'build', 'release', 'out', 'python'),
]
for path in build_paths:
    abs_path = os.path.abspath(path)
    if os.path.exists(abs_path):
        sys.path.insert(0, abs_path)
        break

import numpy as np

try:
    import mplugdistortion
except ImportError:
    print("Error: Could not import mplugdistortion module.")
    print("Make sure you've built the project with Python support enabled.")
    print("The module should be at: build/debug/out/python/mplugdistortion.*.so")
    sys.exit(1)

try:
    import matplotlib.pyplot as plt
    from matplotlib.gridspec import GridSpec
except ImportError:
    print("Error: matplotlib not found. Install with: pip install matplotlib")
    sys.exit(1)


# Algorithm names for display
ALGORITHM_NAMES = [
    "Hard Clip",
    "Soft Clip (tanh)",
    "Tube",
    "Foldback",
    "Bitcrusher"
]


def print_plugin_info():
    """Print plugin information."""
    print("=" * 60)
    print(f"Plugin: {mplugdistortion.plugin_name()}")
    print("=" * 60)

    info = mplugdistortion.get_info()
    print(f"  Input channels:  {info['total_input_channels']}")
    print(f"  Output channels: {info['total_output_channels']}")
    print(f"  Parameters:      {info['parameter_count']}")
    print()

    print("Parameters:")
    for i, param in enumerate(mplugdistortion.list_parameters()):
        print(f"  [{i}] {param.name}: {param.min_value} to {param.max_value} {param.unit}")
    print()


def create_ramp(num_channels: int, num_frames: int) -> np.ndarray:
    """Create a linear ramp from -1 to 1 for transfer function visualization."""
    signal = np.zeros((num_channels, num_frames), dtype=np.float32)
    ramp = np.linspace(-1.0, 1.0, num_frames).astype(np.float32)
    for ch in range(num_channels):
        signal[ch, :] = ramp
    return signal


def create_sine_wave(num_channels: int, num_frames: int,
                     frequency: float, sample_rate: float,
                     amplitude: float = 0.5) -> np.ndarray:
    """Create a sine wave signal."""
    t = np.arange(num_frames) / sample_rate
    sine = (np.sin(2 * np.pi * frequency * t) * amplitude).astype(np.float32)
    signal = np.zeros((num_channels, num_frames), dtype=np.float32)
    for ch in range(num_channels):
        signal[ch, :] = sine
    return signal


def process_audio(plugin, input_signal: np.ndarray) -> np.ndarray:
    """Process audio through the plugin."""
    output_signal = np.zeros_like(input_signal)
    plugin.process(input_signal, output_signal)
    return output_signal


def plot_transfer_functions(fig, gs, plugin, sample_rate, num_frames=1024):
    """Plot transfer functions for each algorithm at various drive settings."""
    drive_values = [6.0, 12.0, 24.0]  # dB
    colors = ['#2ecc71', '#f39c12', '#e74c3c']  # Green, Orange, Red

    ramp = create_ramp(2, num_frames)
    input_levels = ramp[0, :]

    for algo_idx in range(5):
        ax = fig.add_subplot(gs[algo_idx // 3, algo_idx % 3])

        for drive, color in zip(drive_values, colors):
            plugin.reset()
            plugin.set_parameter_value(0, drive)    # Drive
            plugin.set_parameter_value(1, algo_idx) # Algorithm
            plugin.set_parameter_value(2, 100.0)    # Mix 100%
            plugin.set_parameter_value(3, 0.0)      # Output 0 dB

            output = process_audio(plugin, ramp.copy())
            ax.plot(input_levels, output[0, :], color=color,
                    linewidth=1.5, label=f'{drive:.0f} dB', alpha=0.8)

        ax.axhline(y=0, color='gray', linestyle='-', linewidth=0.5, alpha=0.3)
        ax.axvline(x=0, color='gray', linestyle='-', linewidth=0.5, alpha=0.3)
        ax.plot([-1, 1], [-1, 1], 'k--', linewidth=0.8, alpha=0.3, label='Linear')

        ax.set_xlim(-1.1, 1.1)
        ax.set_ylim(-1.5, 1.5)
        ax.set_xlabel('Input')
        ax.set_ylabel('Output')
        ax.set_title(f'{ALGORITHM_NAMES[algo_idx]}')
        ax.legend(loc='lower right', fontsize=8)
        ax.grid(True, alpha=0.3)
        ax.set_aspect('equal', adjustable='box')


def plot_waveform_comparison(fig, gs, plugin, sample_rate):
    """Plot waveform comparisons for a sine wave through each algorithm."""
    num_frames = int(sample_rate * 0.02)  # 20ms
    freq = 200.0  # Hz
    sine = create_sine_wave(2, num_frames, freq, sample_rate, amplitude=0.7)
    time_ms = np.arange(num_frames) / sample_rate * 1000

    ax = fig.add_subplot(gs[2, :])

    # Plot input
    ax.plot(time_ms, sine[0, :], 'k-', linewidth=1.5, label='Input', alpha=0.5)

    colors = ['#3498db', '#9b59b6', '#1abc9c', '#e67e22', '#95a5a6']

    for algo_idx, (name, color) in enumerate(zip(ALGORITHM_NAMES, colors)):
        plugin.reset()
        plugin.set_parameter_value(0, 18.0)     # Drive 18 dB
        plugin.set_parameter_value(1, algo_idx) # Algorithm
        plugin.set_parameter_value(2, 100.0)    # Mix 100%
        plugin.set_parameter_value(3, -6.0)     # Output -6 dB (compensate)

        output = process_audio(plugin, sine.copy())
        ax.plot(time_ms, output[0, :], color=color, linewidth=1.2,
                label=name, alpha=0.8)

    ax.set_xlim(0, time_ms[-1])
    ax.set_ylim(-1.2, 1.2)
    ax.set_xlabel('Time (ms)')
    ax.set_ylabel('Amplitude')
    ax.set_title('Waveform Comparison (200 Hz sine, 18 dB drive)')
    ax.legend(loc='upper right', ncol=3, fontsize=8)
    ax.grid(True, alpha=0.3)


def plot_drive_sweep(fig, gs, plugin, sample_rate):
    """Plot output level vs drive for each algorithm."""
    ax = fig.add_subplot(gs[3, :])

    num_frames = int(sample_rate * 0.1)  # 100ms
    sine = create_sine_wave(2, num_frames, 1000.0, sample_rate, amplitude=0.5)

    drive_values = np.linspace(0, 40, 41)
    colors = ['#3498db', '#9b59b6', '#1abc9c', '#e67e22', '#95a5a6']

    input_rms = np.sqrt(np.mean(sine**2))
    input_level_db = 20 * np.log10(input_rms + 1e-10)

    for algo_idx, (name, color) in enumerate(zip(ALGORITHM_NAMES, colors)):
        output_levels = []

        for drive in drive_values:
            plugin.reset()
            plugin.set_parameter_value(0, drive)    # Drive
            plugin.set_parameter_value(1, algo_idx) # Algorithm
            plugin.set_parameter_value(2, 100.0)    # Mix 100%
            plugin.set_parameter_value(3, 0.0)      # Output 0 dB

            output = process_audio(plugin, sine.copy())
            rms = np.sqrt(np.mean(output**2))
            output_levels.append(20 * np.log10(rms + 1e-10))

        ax.plot(drive_values, output_levels, color=color,
                linewidth=2, label=name, alpha=0.8)

    # Expected linear response
    ax.plot(drive_values, drive_values + input_level_db, 'k--',
            linewidth=1.5, alpha=0.3, label='Linear')

    ax.set_xlim(0, 40)
    ax.set_xlabel('Drive (dB)')
    ax.set_ylabel('Output Level (dB RMS)')
    ax.set_title('Compression Characteristic')
    ax.legend(loc='lower right', ncol=3, fontsize=8)
    ax.grid(True, alpha=0.3)


def plot_spectrum_comparison(fig, gs, plugin, sample_rate):
    """Plot frequency spectrum showing harmonic content."""
    ax = fig.add_subplot(gs[4, :])

    num_frames = int(sample_rate * 0.5)  # 500ms for good frequency resolution
    freq = 440.0  # A4
    sine = create_sine_wave(2, num_frames, freq, sample_rate, amplitude=0.5)

    colors = ['#3498db', '#9b59b6', '#1abc9c', '#e67e22', '#95a5a6']

    for algo_idx, (name, color) in enumerate(zip(ALGORITHM_NAMES, colors)):
        plugin.reset()
        plugin.set_parameter_value(0, 24.0)     # Drive 24 dB
        plugin.set_parameter_value(1, algo_idx) # Algorithm
        plugin.set_parameter_value(2, 100.0)    # Mix 100%
        plugin.set_parameter_value(3, 0.0)      # Output 0 dB

        output = process_audio(plugin, sine.copy())

        # Compute FFT
        fft = np.abs(np.fft.rfft(output[0, :]))
        fft_db = 20 * np.log10(fft + 1e-10)
        freqs = np.fft.rfftfreq(num_frames, 1/sample_rate)

        # Normalize to fundamental
        fundamental_idx = np.argmax(fft)
        fft_db = fft_db - fft_db[fundamental_idx]

        ax.plot(freqs, fft_db, color=color, linewidth=1,
                label=name, alpha=0.7)

    ax.set_xlim(0, 8000)
    ax.set_ylim(-80, 10)
    ax.set_xlabel('Frequency (Hz)')
    ax.set_ylabel('Magnitude (dB, normalized)')
    ax.set_title(f'Harmonic Content (440 Hz fundamental, 24 dB drive)')
    ax.legend(loc='upper right', ncol=5, fontsize=8)
    ax.grid(True, alpha=0.3)

    # Mark harmonics
    for n in range(1, 10):
        ax.axvline(x=freq * n, color='gray', linestyle=':',
                   linewidth=0.5, alpha=0.5)


def demo_distortion():
    """Main demo function."""
    sample_rate = 48000.0
    block_size = 4096

    # Create plugin instance
    plugin = mplugdistortion.Plugin()
    plugin.prepare(sample_rate, block_size)

    # Create figure
    fig = plt.figure(figsize=(14, 16))
    fig.suptitle(f'{mplugdistortion.plugin_name()} - Algorithm Comparison',
                 fontsize=14, fontweight='bold')

    gs = GridSpec(5, 3, figure=fig, hspace=0.35, wspace=0.3,
                  height_ratios=[1, 1, 0.8, 0.8, 0.8])

    print("Plotting transfer functions...")
    plot_transfer_functions(fig, gs, plugin, sample_rate)

    print("Plotting waveform comparison...")
    plot_waveform_comparison(fig, gs, plugin, sample_rate)

    print("Plotting drive sweep...")
    plot_drive_sweep(fig, gs, plugin, sample_rate)

    print("Plotting spectrum comparison...")
    plot_spectrum_comparison(fig, gs, plugin, sample_rate)

    plt.tight_layout()

    # Save plot
    output_path = os.path.join(os.path.dirname(__file__), 'distortion_demo_output.png')
    plt.savefig(output_path, dpi=150, bbox_inches='tight')
    print(f"\nSaved plot to: {output_path}")

    plt.show()


if __name__ == '__main__':
    print_plugin_info()
    demo_distortion()
    print("\nDemo complete!")
