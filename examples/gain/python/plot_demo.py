#!/usr/bin/env python3
"""
MPlug Gain Plugin - Visualization Demo

This script demonstrates using the mplug Python bindings to:
1. Load and configure a plugin
2. Process audio signals (impulse, sine wave)
3. Visualize the results with matplotlib

Usage:
    python plot_demo.py

Requirements:
    pip install numpy matplotlib

The script expects the mpluggain module to be built and available.
You can either:
    - Add the build output directory to PYTHONPATH
    - Copy the .so/.pyd file to this directory
    - Install the module system-wide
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
    import mpluggain
except ImportError:
    print("Error: Could not import mpluggain module.")
    print("Make sure you've built the project with Python support enabled.")
    print("The module should be at: build/debug/out/python/mpluggain.*.so")
    sys.exit(1)

try:
    import matplotlib.pyplot as plt
    from matplotlib.gridspec import GridSpec
except ImportError:
    print("Error: matplotlib not found. Install with: pip install matplotlib")
    sys.exit(1)


def print_plugin_info():
    """Print plugin information."""
    print("=" * 60)
    print(f"Plugin: {mpluggain.plugin_name()}")
    print("=" * 60)

    info = mpluggain.get_info()
    print(f"  Input channels:  {info['total_input_channels']}")
    print(f"  Output channels: {info['total_output_channels']}")
    print(f"  Parameters:      {info['parameter_count']}")
    print()

    print("Parameters:")
    for i, param in enumerate(mpluggain.list_parameters()):
        print(f"  [{i}] {param.name}: {param.min_value} to {param.max_value} {param.unit}")
    print()


def create_impulse(num_channels: int, num_frames: int) -> np.ndarray:
    """Create an impulse signal (single sample at 1.0, rest zeros)."""
    signal = np.zeros((num_channels, num_frames), dtype=np.float32)
    signal[:, 0] = 1.0
    return signal


def create_sine_wave(num_channels: int, num_frames: int,
                     frequency: float, sample_rate: float) -> np.ndarray:
    """Create a sine wave signal."""
    t = np.arange(num_frames) / sample_rate
    sine = np.sin(2 * np.pi * frequency * t).astype(np.float32)
    signal = np.zeros((num_channels, num_frames), dtype=np.float32)
    for ch in range(num_channels):
        signal[ch, :] = sine
    return signal


def create_chirp(num_channels: int, num_frames: int,
                 start_freq: float, end_freq: float, sample_rate: float) -> np.ndarray:
    """Create a chirp signal (frequency sweep)."""
    t = np.arange(num_frames) / sample_rate
    duration = num_frames / sample_rate
    # Linear chirp
    phase = 2 * np.pi * (start_freq * t + (end_freq - start_freq) * t**2 / (2 * duration))
    chirp = np.sin(phase).astype(np.float32)
    signal = np.zeros((num_channels, num_frames), dtype=np.float32)
    for ch in range(num_channels):
        signal[ch, :] = chirp
    return signal


def process_audio(plugin, input_signal: np.ndarray) -> np.ndarray:
    """Process audio through the plugin."""
    output_signal = np.zeros_like(input_signal)
    plugin.process(input_signal, output_signal)
    return output_signal


def plot_waveform_comparison(ax, input_signal: np.ndarray, output_signal: np.ndarray,
                             sample_rate: float, title: str, channel: int = 0):
    """Plot input vs output waveform comparison."""
    num_frames = input_signal.shape[1]
    time_ms = np.arange(num_frames) / sample_rate * 1000

    ax.plot(time_ms, input_signal[channel, :], 'b-', alpha=0.7, label='Input', linewidth=0.8)
    ax.plot(time_ms, output_signal[channel, :], 'r-', alpha=0.7, label='Output', linewidth=0.8)
    ax.set_xlabel('Time (ms)')
    ax.set_ylabel('Amplitude')
    ax.set_title(title)
    ax.legend(loc='upper right')
    ax.grid(True, alpha=0.3)
    ax.set_xlim(0, time_ms[-1])


def plot_spectrogram(ax, signal: np.ndarray, sample_rate: float, title: str, channel: int = 0):
    """Plot spectrogram of a signal."""
    # Use a reasonable NFFT for visualization
    nfft = min(1024, signal.shape[1] // 4)
    if nfft < 64:
        nfft = 64

    ax.specgram(signal[channel, :], NFFT=nfft, Fs=sample_rate,
                noverlap=nfft//2, cmap='viridis')
    ax.set_xlabel('Time (s)')
    ax.set_ylabel('Frequency (Hz)')
    ax.set_title(title)


def plot_frequency_response(ax, input_signal: np.ndarray, output_signal: np.ndarray,
                            sample_rate: float, title: str, channel: int = 0):
    """Plot frequency response (magnitude)."""
    # Compute FFT
    n = input_signal.shape[1]
    freq = np.fft.rfftfreq(n, 1/sample_rate)

    input_fft = np.abs(np.fft.rfft(input_signal[channel, :]))
    output_fft = np.abs(np.fft.rfft(output_signal[channel, :]))

    # Avoid division by zero
    input_fft = np.maximum(input_fft, 1e-10)
    output_fft = np.maximum(output_fft, 1e-10)

    # Convert to dB
    input_db = 20 * np.log10(input_fft)
    output_db = 20 * np.log10(output_fft)

    ax.semilogx(freq[1:], input_db[1:], 'b-', alpha=0.7, label='Input', linewidth=0.8)
    ax.semilogx(freq[1:], output_db[1:], 'r-', alpha=0.7, label='Output', linewidth=0.8)
    ax.set_xlabel('Frequency (Hz)')
    ax.set_ylabel('Magnitude (dB)')
    ax.set_title(title)
    ax.legend(loc='upper right')
    ax.grid(True, alpha=0.3, which='both')
    ax.set_xlim(20, sample_rate/2)


def demo_gain_effect():
    """Demonstrate the gain effect with various signals."""
    # Configuration
    sample_rate = 48000.0
    block_size = 4096
    num_channels = 2

    # Create plugin instance
    plugin = mpluggain.Plugin()
    plugin.prepare(sample_rate, block_size)

    # Create figure with subplots
    fig = plt.figure(figsize=(14, 10))
    fig.suptitle(f'{mpluggain.plugin_name()} - Audio Processing Demo', fontsize=14, fontweight='bold')

    gs = GridSpec(3, 3, figure=fig, hspace=0.35, wspace=0.3)

    # Test 1: Impulse response at different gain settings
    print("Processing impulse responses...")
    impulse = create_impulse(num_channels, 512)

    gains = [0.0, -6.0, -12.0]  # dB
    colors = ['g', 'C1', 'r']  # green, orange, red

    ax1 = fig.add_subplot(gs[0, 0])
    time_ms = np.arange(512) / sample_rate * 1000

    for gain, color in zip(gains, colors):
        plugin.reset()
        plugin.set_parameter_value(0, gain)
        output = process_audio(plugin, impulse)
        markerline, stemlines, baseline = ax1.stem(
            time_ms[:20], output[0, :20], label=f'{gain} dB')
        plt.setp(stemlines, color=color)
        plt.setp(markerline, color=color)
        baseline.set_visible(False)

    ax1.set_xlabel('Time (ms)')
    ax1.set_ylabel('Amplitude')
    ax1.set_title('Impulse Response at Different Gains')
    ax1.legend(loc='upper right')
    ax1.grid(True, alpha=0.3)

    # Test 2: Sine wave at 440 Hz
    print("Processing 440 Hz sine wave...")
    plugin.reset()
    plugin.set_parameter_value(0, -6.0)  # -6 dB gain

    sine_frames = int(sample_rate * 0.1)  # 100ms
    sine_440 = create_sine_wave(num_channels, sine_frames, 440.0, sample_rate)
    sine_440_out = process_audio(plugin, sine_440)

    ax2 = fig.add_subplot(gs[0, 1])
    plot_waveform_comparison(ax2, sine_440, sine_440_out, sample_rate,
                             'Sine Wave 440 Hz (-6 dB Gain)')
    ax2.set_xlim(0, 10)  # Show first 10ms

    # Test 3: Chirp signal (frequency sweep)
    print("Processing chirp signal...")
    plugin.reset()
    plugin.set_parameter_value(0, -3.0)  # -3 dB gain

    chirp_frames = int(sample_rate * 0.5)  # 500ms
    chirp = create_chirp(num_channels, chirp_frames, 100.0, 10000.0, sample_rate)
    chirp_out = process_audio(plugin, chirp)

    ax3 = fig.add_subplot(gs[0, 2])
    plot_waveform_comparison(ax3, chirp, chirp_out, sample_rate,
                             'Chirp 100-10kHz (-3 dB Gain)')

    # Test 4: Spectrogram comparison for chirp
    ax4 = fig.add_subplot(gs[1, 0])
    plot_spectrogram(ax4, chirp, sample_rate, 'Chirp Input Spectrogram')

    ax5 = fig.add_subplot(gs[1, 1])
    plot_spectrogram(ax5, chirp_out, sample_rate, 'Chirp Output Spectrogram (-3 dB)')

    # Test 5: White noise frequency response
    print("Processing white noise...")
    plugin.reset()
    plugin.set_parameter_value(0, -6.0)

    noise_frames = int(sample_rate * 0.5)  # 500ms
    noise = np.random.randn(num_channels, noise_frames).astype(np.float32) * 0.5
    noise_out = process_audio(plugin, noise)

    ax6 = fig.add_subplot(gs[1, 2])
    plot_frequency_response(ax6, noise, noise_out, sample_rate,
                            'Frequency Response (-6 dB Gain)')

    # Test 6: Gain sweep visualization
    print("Processing gain sweep...")
    ax7 = fig.add_subplot(gs[2, :])

    test_signal = create_sine_wave(num_channels, 1024, 1000.0, sample_rate)
    gain_values = np.linspace(-60, 12, 50)
    output_levels = []

    for gain in gain_values:
        plugin.reset()
        plugin.set_parameter_value(0, gain)
        output = process_audio(plugin, test_signal.copy())
        rms = np.sqrt(np.mean(output**2))
        output_levels.append(20 * np.log10(rms + 1e-10))

    input_rms = np.sqrt(np.mean(test_signal**2))
    input_level = 20 * np.log10(input_rms)

    ax7.plot(gain_values, output_levels, 'b-', linewidth=2, label='Output Level')
    ax7.axhline(y=input_level, color='g', linestyle='--', alpha=0.7, label=f'Input Level ({input_level:.1f} dB)')
    ax7.plot(gain_values, gain_values + input_level, 'r--', alpha=0.5, label='Expected (Linear)')
    ax7.set_xlabel('Gain Setting (dB)')
    ax7.set_ylabel('Output Level (dB RMS)')
    ax7.set_title('Gain Transfer Characteristic')
    ax7.legend(loc='lower right')
    ax7.grid(True, alpha=0.3)
    ax7.set_xlim(-60, 12)

    plt.tight_layout()

    # Save and show
    output_path = os.path.join(os.path.dirname(__file__), 'gain_demo_output.png')
    plt.savefig(output_path, dpi=150, bbox_inches='tight')
    print(f"\nSaved plot to: {output_path}")

    plt.show()


if __name__ == '__main__':
    print_plugin_info()
    demo_gain_effect()
    print("\nDemo complete!")
