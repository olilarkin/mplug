#pragma once

#include "mplug_python_adapter.h"

#include <nanobind/nanobind.h>

namespace nb = nanobind;

// Main macro for creating a Python module from an mplug plugin
// Usage: MPLUG_PYTHON_MODULE(module_name, PluginClass)
//
// Example:
//   MPLUG_PYTHON_MODULE(mplug_gain, MPlugGain)
//
// This creates a Python module with:
//   - Common types (BusInfo, ParameterInfo)
//   - A Plugin class wrapping the specified plugin
//   - Module-level metadata functions
//
#define MPLUG_PYTHON_MODULE(module_name, PluginClass)                                                                            \
  NB_MODULE(module_name, m)                                                                                                      \
  {                                                                                                                              \
    m.doc() = "MPlug Python bindings for " #PluginClass;                                                                         \
                                                                                                                                 \
    /* Register common types */                                                                                                  \
    mplug::python::registerCommonTypes(m);                                                                                       \
                                                                                                                                 \
    /* Register the plugin class */                                                                                              \
    mplug::python::registerPlugin<PluginClass>(m, "Plugin");                                                                     \
                                                                                                                                 \
    /* Add module-level convenience functions */                                                                                 \
    m.def("plugin_name", []() { return std::string(PluginClass::name()); }, "Get the plugin name");                              \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "get_info",                                                                                                              \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::dict info;                                                                                                         \
          info["name"] = std::string(PluginClass::name());                                                                       \
          info["input_bus_count"] = PluginClass::inputBusCount();                                                                \
          info["output_bus_count"] = PluginClass::outputBusCount();                                                              \
          info["parameter_count"] = PluginClass::parameterCount();                                                               \
          info["total_input_channels"] = mplug::totalInputChannels<PluginClass>();                                               \
          info["total_output_channels"] = mplug::totalOutputChannels<PluginClass>();                                             \
          return info;                                                                                                           \
        },                                                                                                                       \
        "Get plugin information as a dictionary");                                                                               \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_parameters",                                                                                                       \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list params;                                                                                                       \
          for (std::size_t i = 0; i < PluginClass::parameterCount(); ++i)                                                        \
          {                                                                                                                      \
            params.append(mplug::python::toParameterInfo(PluginClass::parameterInfo(i)));                                        \
          }                                                                                                                      \
          return params;                                                                                                         \
        },                                                                                                                       \
        "Get a list of all parameter info");                                                                                     \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_input_buses",                                                                                                      \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list buses;                                                                                                        \
          for (std::size_t i = 0; i < PluginClass::inputBusCount(); ++i)                                                         \
          {                                                                                                                      \
            buses.append(mplug::python::toBusInfo(PluginClass::inputBusInfo(i)));                                                \
          }                                                                                                                      \
          return buses;                                                                                                          \
        },                                                                                                                       \
        "Get a list of all input bus info");                                                                                     \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_output_buses",                                                                                                     \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list buses;                                                                                                        \
          for (std::size_t i = 0; i < PluginClass::outputBusCount(); ++i)                                                        \
          {                                                                                                                      \
            buses.append(mplug::python::toBusInfo(PluginClass::outputBusInfo(i)));                                               \
          }                                                                                                                      \
          return buses;                                                                                                          \
        },                                                                                                                       \
        "Get a list of all output bus info");                                                                                    \
  }

// Variant macro that also exposes the plugin under its own class name
// Usage: MPLUG_PYTHON_MODULE_NAMED(module_name, PluginClass, PythonClassName)
//
// Example:
//   MPLUG_PYTHON_MODULE_NAMED(mplug_gain, MPlugGain, Gain)
//
// This creates the same module but names the class "Gain" instead of "Plugin"
//
#define MPLUG_PYTHON_MODULE_NAMED(module_name, PluginClass, PythonClassName)                                                     \
  NB_MODULE(module_name, m)                                                                                                      \
  {                                                                                                                              \
    m.doc() = "MPlug Python bindings for " #PluginClass;                                                                         \
                                                                                                                                 \
    /* Register common types */                                                                                                  \
    mplug::python::registerCommonTypes(m);                                                                                       \
                                                                                                                                 \
    /* Register the plugin class with custom name */                                                                             \
    mplug::python::registerPlugin<PluginClass>(m, #PythonClassName);                                                             \
                                                                                                                                 \
    /* Add module-level convenience functions */                                                                                 \
    m.def("plugin_name", []() { return std::string(PluginClass::name()); }, "Get the plugin name");                              \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "get_info",                                                                                                              \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::dict info;                                                                                                         \
          info["name"] = std::string(PluginClass::name());                                                                       \
          info["input_bus_count"] = PluginClass::inputBusCount();                                                                \
          info["output_bus_count"] = PluginClass::outputBusCount();                                                              \
          info["parameter_count"] = PluginClass::parameterCount();                                                               \
          info["total_input_channels"] = mplug::totalInputChannels<PluginClass>();                                               \
          info["total_output_channels"] = mplug::totalOutputChannels<PluginClass>();                                             \
          return info;                                                                                                           \
        },                                                                                                                       \
        "Get plugin information as a dictionary");                                                                               \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_parameters",                                                                                                       \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list params;                                                                                                       \
          for (std::size_t i = 0; i < PluginClass::parameterCount(); ++i)                                                        \
          {                                                                                                                      \
            params.append(mplug::python::toParameterInfo(PluginClass::parameterInfo(i)));                                        \
          }                                                                                                                      \
          return params;                                                                                                         \
        },                                                                                                                       \
        "Get a list of all parameter info");                                                                                     \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_input_buses",                                                                                                      \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list buses;                                                                                                        \
          for (std::size_t i = 0; i < PluginClass::inputBusCount(); ++i)                                                         \
          {                                                                                                                      \
            buses.append(mplug::python::toBusInfo(PluginClass::inputBusInfo(i)));                                                \
          }                                                                                                                      \
          return buses;                                                                                                          \
        },                                                                                                                       \
        "Get a list of all input bus info");                                                                                     \
                                                                                                                                 \
    m.def(                                                                                                                       \
        "list_output_buses",                                                                                                     \
        []()                                                                                                                     \
        {                                                                                                                        \
          nb::list buses;                                                                                                        \
          for (std::size_t i = 0; i < PluginClass::outputBusCount(); ++i)                                                        \
          {                                                                                                                      \
            buses.append(mplug::python::toBusInfo(PluginClass::outputBusInfo(i)));                                               \
          }                                                                                                                      \
          return buses;                                                                                                          \
        },                                                                                                                       \
        "Get a list of all output bus info");                                                                                    \
  }
