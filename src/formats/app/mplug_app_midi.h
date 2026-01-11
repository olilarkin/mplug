#pragma once

#include <libremidi/libremidi.hpp>

#include <choc/containers/choc_SingleReaderSingleWriterFIFO.h>

#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mplug::app
{

// MIDI device information for UI display
struct MidiInputDevice
{
  std::string name;         // Unique identifier for matching
  std::string displayName;  // User-friendly display name
  libremidi::input_port port;
};

struct MidiOutputDevice
{
  std::string name;
  std::string displayName;
  libremidi::output_port port;
};

// UMP-based MIDI event for audio thread consumption
struct MidiEvent
{
  libremidi::ump message;
};

// Manages MIDI input/output using libremidi with MIDI 2.0 UMP support
class MidiManager
{
public:
  MidiManager()
    : mObserver(
        {.track_hardware = true, .track_virtual = true},
        libremidi::midi1::observer_default_configuration())
  {
    mInputFifo.reset(4096);
  }

  ~MidiManager()
  {
    closeAllInputs();
    closeAllOutputs();
  }

  // Device enumeration (call from main thread only on macOS)
  std::vector<MidiInputDevice> getInputDevices()
  {
    std::vector<MidiInputDevice> result;
    auto ports = mObserver.get_input_ports();
    for (const auto& port : ports)
    {
      MidiInputDevice device;
      device.name = port.display_name.empty() ? port.port_name : port.display_name;
      device.displayName = device.name;
      device.port = port;
      result.push_back(std::move(device));
    }
    return result;
  }

  std::vector<MidiOutputDevice> getOutputDevices()
  {
    std::vector<MidiOutputDevice> result;
    auto ports = mObserver.get_output_ports();
    for (const auto& port : ports)
    {
      MidiOutputDevice device;
      device.name = port.display_name.empty() ? port.port_name : port.display_name;
      device.displayName = device.name;
      device.port = port;
      result.push_back(std::move(device));
    }
    return result;
  }

  // Open input device by name (empty = all devices)
  void openInput(const std::string& deviceName)
  {
    std::lock_guard<std::mutex> lock(mMutex);

    closeAllInputsLocked();

    auto ports = mObserver.get_input_ports();
    for (const auto& port : ports)
    {
      std::string name = port.display_name.empty() ? port.port_name : port.display_name;

      // If deviceName is empty, open all devices; otherwise match by name
      if (deviceName.empty() || name == deviceName)
      {
        // Configure for MIDI 1.0 input with UMP conversion
        libremidi::input_configuration config;
        config.on_message = [this](const libremidi::message& msg)
        {
          // Convert MIDI 1.0 message to UMP format for unified processing
          if (msg.size() >= 1)
          {
            MidiEvent event;
            uint8_t status = msg[0];
            uint8_t data1 = msg.size() > 1 ? msg[1] : 0;
            uint8_t data2 = msg.size() > 2 ? msg[2] : 0;

            // Build UMP MIDI 1.0 Channel Voice message
            // Format: [type(4) | group(4) | status(8) | data1(8) | data2(8)]
            uint32_t umpWord = (0x2 << 28)           // MIDI 1.0 Channel Voice type
                             | (0x0 << 24)           // Group 0
                             | (static_cast<uint32_t>(status) << 16)
                             | (static_cast<uint32_t>(data1) << 8)
                             | static_cast<uint32_t>(data2);
            event.message.data[0] = umpWord;
            mInputFifo.push(event);
          }
        };
        config.ignore_sysex = true;
        config.ignore_timing = true;
        config.ignore_sensing = true;

        auto input = std::make_unique<libremidi::midi_in>(config);
        if (input->open_port(port, "MPlug Input") == stdx::error{})
        {
          mInputs.push_back(std::move(input));
        }

        // If specific device requested and found, stop searching
        if (!deviceName.empty())
          break;
      }
    }
  }

  // Open output device by name (empty = all devices)
  void openOutput(const std::string& deviceName)
  {
    std::lock_guard<std::mutex> lock(mMutex);

    closeAllOutputsLocked();

    auto ports = mObserver.get_output_ports();
    for (const auto& port : ports)
    {
      std::string name = port.display_name.empty() ? port.port_name : port.display_name;

      if (deviceName.empty() || name == deviceName)
      {
        auto output = std::make_unique<libremidi::midi_out>(libremidi::output_configuration{});
        if (output->open_port(port, "MPlug Output") == stdx::error{})
        {
          mOutputs.push_back(std::move(output));
        }

        if (!deviceName.empty())
          break;
      }
    }
  }

  void closeAllInputs()
  {
    std::lock_guard<std::mutex> lock(mMutex);
    closeAllInputsLocked();
  }

  void closeAllOutputs()
  {
    std::lock_guard<std::mutex> lock(mMutex);
    closeAllOutputsLocked();
  }

  // Audio thread interface - lock-free
  bool popMidiEvent(MidiEvent& event)
  {
    return mInputFifo.pop(event);
  }

  // Send UMP message to all open outputs
  void sendUmp(const libremidi::ump& message)
  {
    // Note: This is called from audio thread, but libremidi output is thread-safe
    std::lock_guard<std::mutex> lock(mMutex);
    for (auto& output : mOutputs)
    {
      output->send_ump(message);
    }
  }

  // Send raw MIDI 1.0 message (will be auto-converted to UMP internally)
  void sendMessage(const uint8_t* data, size_t size)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    for (auto& output : mOutputs)
    {
      output->send_message(data, size);
    }
  }

private:
  void closeAllInputsLocked()
  {
    for (auto& input : mInputs)
    {
      input->close_port();
    }
    mInputs.clear();
  }

  void closeAllOutputsLocked()
  {
    for (auto& output : mOutputs)
    {
      output->close_port();
    }
    mOutputs.clear();
  }

  libremidi::observer mObserver;
  std::vector<std::unique_ptr<libremidi::midi_in>> mInputs;
  std::vector<std::unique_ptr<libremidi::midi_out>> mOutputs;
  choc::fifo::SingleReaderSingleWriterFIFO<MidiEvent> mInputFifo;
  std::mutex mMutex;  // Protects mInputs and mOutputs for device management
};

} // namespace mplug::app
