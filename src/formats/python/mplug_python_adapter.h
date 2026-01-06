#pragma once

#include <mplug/mplug_plugin.h>

#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace nb = nanobind;

namespace mplug::python
{

// Python-accessible wrapper for BusInfo
struct PyBusInfo
{
  std::string name;
  int channelCount;
  std::string type;
  bool optional;
  bool flexible;
};

// Python-accessible wrapper for ParameterInfo
struct PyParameterInfo
{
  std::string name;
  std::string shortName;
  double minValue;
  double maxValue;
  double defaultValue;
  std::string unit;
  bool automatable;
  bool stepped;
  bool hidden;
  bool bypass;
  bool readOnly;
};

inline std::string busTypeToString(BusType type)
{
  switch (type)
  {
    case BusType::Main: return "main";
    case BusType::Aux: return "aux";
    case BusType::SideChain: return "sidechain";
    default: return "unknown";
  }
}

inline std::string unitToString(ParameterUnit unit)
{
  switch (unit)
  {
    case ParameterUnit::Generic: return "generic";
    case ParameterUnit::Decibels: return "dB";
    case ParameterUnit::Percent: return "%";
    case ParameterUnit::Hertz: return "Hz";
    case ParameterUnit::Milliseconds: return "ms";
    case ParameterUnit::Seconds: return "s";
    case ParameterUnit::Samples: return "samples";
    case ParameterUnit::Semitones: return "st";
    case ParameterUnit::Cents: return "cents";
    case ParameterUnit::Octaves: return "oct";
    case ParameterUnit::Pan: return "pan";
    case ParameterUnit::Ratio: return "ratio";
    default: return "unknown";
  }
}

inline PyBusInfo toBusInfo(const BusInfo& info)
{
  return {
    .name = std::string(info.name),
    .channelCount = info.channelCount,
    .type = busTypeToString(info.type),
    .optional = info.isOptional(),
    .flexible = info.isFlexible()
  };
}

inline PyParameterInfo toParameterInfo(const ParameterInfo& info)
{
  return {
    .name = std::string(info.name),
    .shortName = std::string(info.shortName),
    .minValue = info.minValue,
    .maxValue = info.maxValue,
    .defaultValue = info.defaultValue,
    .unit = unitToString(info.unit),
    .automatable = info.isAutomatable(),
    .stepped = info.isStepped(),
    .hidden = info.isHidden(),
    .bypass = info.isBypass(),
    .readOnly = info.isReadOnly()
  };
}

// NumPy array types for audio processing
// Shape: [channels, frames], C-contiguous
// Use -1 for dynamic dimensions
using NumpyInputArray = nb::ndarray<const float, nb::ndim<2>, nb::c_contig, nb::device::cpu>;
using NumpyOutputArray = nb::ndarray<float, nb::ndim<2>, nb::c_contig, nb::device::cpu>;

// Python adapter template - wraps any mplug Plugin for Python access
template<Plugin PluginType>
class PythonAdapter
{
public:
  PythonAdapter() = default;

  // Static metadata accessors
  static std::string_view name() { return PluginType::name(); }
  static std::size_t inputBusCount() { return PluginType::inputBusCount(); }
  static std::size_t outputBusCount() { return PluginType::outputBusCount(); }
  static std::size_t parameterCount() { return PluginType::parameterCount(); }
  static int totalInputChannels() { return mplug::totalInputChannels<PluginType>(); }
  static int totalOutputChannels() { return mplug::totalOutputChannels<PluginType>(); }

  static PyBusInfo inputBusInfo(std::size_t index)
  {
    if (index >= PluginType::inputBusCount())
    {
      throw std::out_of_range("Input bus index out of range");
    }
    return toBusInfo(PluginType::inputBusInfo(index));
  }

  static PyBusInfo outputBusInfo(std::size_t index)
  {
    if (index >= PluginType::outputBusCount())
    {
      throw std::out_of_range("Output bus index out of range");
    }
    return toBusInfo(PluginType::outputBusInfo(index));
  }

  static PyParameterInfo parameterInfo(std::size_t index)
  {
    if (index >= PluginType::parameterCount())
    {
      throw std::out_of_range("Parameter index out of range");
    }
    return toParameterInfo(PluginType::parameterInfo(index));
  }

  // Lifecycle methods
  void prepare(double sampleRate, int maxBlockSize)
  {
    mPlugin.prepare(sampleRate, maxBlockSize);
    mPrepared = true;
    mMaxBlockSize = maxBlockSize;
  }

  void reset()
  {
    mPlugin.reset();
  }

  // Parameter access
  double getParameterValue(std::size_t index) const
  {
    if (index >= PluginType::parameterCount())
    {
      throw std::out_of_range("Parameter index out of range");
    }
    return mPlugin.getParameterValue(index);
  }

  void setParameterValue(std::size_t index, double value)
  {
    if (index >= PluginType::parameterCount())
    {
      throw std::out_of_range("Parameter index out of range");
    }
    mPlugin.setParameterValue(index, value);
  }

  // Process audio with numpy arrays
  // Input shape: [channels, frames]
  // Output shape: [channels, frames]
  void process(NumpyInputArray inputs, NumpyOutputArray outputs)
  {
    if (!mPrepared)
    {
      throw std::runtime_error("Plugin not prepared. Call prepare() first.");
    }

    const auto inputChannels = inputs.shape(0);
    const auto inputFrames = inputs.shape(1);
    const auto outputChannels = outputs.shape(0);
    const auto outputFrames = outputs.shape(1);

    // Validate channel counts
    const auto expectedInputChannels = static_cast<std::size_t>(mplug::totalInputChannels<PluginType>());
    const auto expectedOutputChannels = static_cast<std::size_t>(mplug::totalOutputChannels<PluginType>());

    if (inputChannels != expectedInputChannels)
    {
      throw std::invalid_argument(
          "Input array has " + std::to_string(inputChannels) + " channels, expected " + std::to_string(expectedInputChannels));
    }

    if (outputChannels != expectedOutputChannels)
    {
      throw std::invalid_argument(
          "Output array has " + std::to_string(outputChannels) + " channels, expected " + std::to_string(expectedOutputChannels));
    }

    if (inputFrames != outputFrames)
    {
      throw std::invalid_argument("Input and output frame counts must match");
    }

    // Build channel pointer arrays
    // Note: numpy C-contiguous arrays store data row-major, so channel data is contiguous
    std::vector<const float*> inputPtrs(inputChannels);
    std::vector<float*> outputPtrs(outputChannels);

    const float* inputData = inputs.data();
    float* outputData = outputs.data();

    for (std::size_t ch = 0; ch < inputChannels; ++ch)
    {
      inputPtrs[ch] = inputData + ch * inputFrames;
    }

    for (std::size_t ch = 0; ch < outputChannels; ++ch)
    {
      outputPtrs[ch] = outputData + ch * outputFrames;
    }

    // Create CHOC buffer views
    auto inputView = choc::buffer::createChannelArrayView(
        inputPtrs.data(),
        static_cast<choc::buffer::ChannelCount>(inputChannels),
        static_cast<choc::buffer::FrameCount>(inputFrames));

    auto outputView = choc::buffer::createChannelArrayView(
        outputPtrs.data(),
        static_cast<choc::buffer::ChannelCount>(outputChannels),
        static_cast<choc::buffer::FrameCount>(outputFrames));

    // Process audio
    mPlugin.process(inputView, outputView);
  }

  // Convenience method to create output array with correct shape
  static nb::ndarray<nb::numpy, float> createOutputBuffer(std::size_t frames)
  {
    const auto channels = static_cast<std::size_t>(mplug::totalOutputChannels<PluginType>());
    std::size_t shape[2] = {channels, frames};
    return nb::ndarray<nb::numpy, float>(shape, 2);
  }

  // Convenience method to create input array with correct shape
  static nb::ndarray<nb::numpy, float> createInputBuffer(std::size_t frames)
  {
    const auto channels = static_cast<std::size_t>(mplug::totalInputChannels<PluginType>());
    std::size_t shape[2] = {channels, frames};
    return nb::ndarray<nb::numpy, float>(shape, 2);
  }

  // Property accessors
  bool isPrepared() const { return mPrepared; }

private:
  PluginType mPlugin;
  bool mPrepared = false;
  int mMaxBlockSize = 0;
};

// Helper function to register common types shared across all plugin modules
inline void registerCommonTypes(nb::module_& m)
{
  // Register BusInfo struct
  nb::class_<PyBusInfo>(m, "BusInfo")
      .def_ro("name", &PyBusInfo::name, "Bus name")
      .def_ro("channel_count", &PyBusInfo::channelCount, "Number of channels")
      .def_ro("type", &PyBusInfo::type, "Bus type (main, aux, sidechain)")
      .def_ro("optional", &PyBusInfo::optional, "Whether the bus is optional")
      .def_ro("flexible", &PyBusInfo::flexible, "Whether the bus supports flexible channel counts")
      .def("__repr__", [](const PyBusInfo& info)
      {
        return "BusInfo(name='" + info.name + "', channels=" + std::to_string(info.channelCount) +
               ", type='" + info.type + "')";
      });

  // Register ParameterInfo struct
  nb::class_<PyParameterInfo>(m, "ParameterInfo")
      .def_ro("name", &PyParameterInfo::name, "Parameter name")
      .def_ro("short_name", &PyParameterInfo::shortName, "Short parameter name")
      .def_ro("min_value", &PyParameterInfo::minValue, "Minimum value")
      .def_ro("max_value", &PyParameterInfo::maxValue, "Maximum value")
      .def_ro("default_value", &PyParameterInfo::defaultValue, "Default value")
      .def_ro("unit", &PyParameterInfo::unit, "Unit (dB, Hz, %, etc.)")
      .def_ro("automatable", &PyParameterInfo::automatable, "Whether parameter can be automated")
      .def_ro("stepped", &PyParameterInfo::stepped, "Whether parameter has discrete steps")
      .def_ro("hidden", &PyParameterInfo::hidden, "Whether parameter is hidden from UI")
      .def_ro("bypass", &PyParameterInfo::bypass, "Whether this is the bypass parameter")
      .def_ro("read_only", &PyParameterInfo::readOnly, "Whether parameter is read-only")
      .def("__repr__", [](const PyParameterInfo& info)
      {
        return "ParameterInfo(name='" + info.name + "', range=[" + std::to_string(info.minValue) + ", " +
               std::to_string(info.maxValue) + "], default=" + std::to_string(info.defaultValue) +
               ", unit='" + info.unit + "')";
      });
}

// Template function to register a plugin class
template<Plugin PluginType>
void registerPlugin(nb::module_& m, const char* className)
{
  using Adapter = PythonAdapter<PluginType>;

  nb::class_<Adapter>(m, className)
      // Constructor
      .def(nb::init<>())

      // Static metadata as class methods
      .def_static("name", &Adapter::name, "Get plugin name")
      .def_static("input_bus_count", &Adapter::inputBusCount, "Get number of input buses")
      .def_static("output_bus_count", &Adapter::outputBusCount, "Get number of output buses")
      .def_static("parameter_count", &Adapter::parameterCount, "Get number of parameters")
      .def_static("total_input_channels", &Adapter::totalInputChannels, "Get total input channel count")
      .def_static("total_output_channels", &Adapter::totalOutputChannels, "Get total output channel count")
      .def_static("input_bus_info", &Adapter::inputBusInfo, nb::arg("index"), "Get input bus info by index")
      .def_static("output_bus_info", &Adapter::outputBusInfo, nb::arg("index"), "Get output bus info by index")
      .def_static("parameter_info", &Adapter::parameterInfo, nb::arg("index"), "Get parameter info by index")

      // Lifecycle
      .def("prepare", &Adapter::prepare, nb::arg("sample_rate"), nb::arg("max_block_size"),
           "Prepare plugin for processing at given sample rate and block size")
      .def("reset", &Adapter::reset, "Reset plugin state")

      // Parameter access
      .def("get_parameter_value", &Adapter::getParameterValue, nb::arg("index"), "Get parameter value by index")
      .def("set_parameter_value", &Adapter::setParameterValue, nb::arg("index"), nb::arg("value"),
           "Set parameter value by index")

      // Processing
      .def("process", &Adapter::process, nb::arg("inputs"), nb::arg("outputs"),
           "Process audio. Arrays must have shape [channels, frames].")

      // Properties
      .def_prop_ro("is_prepared", &Adapter::isPrepared, "Whether prepare() has been called");
}

}  // namespace mplug::python
