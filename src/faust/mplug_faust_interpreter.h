#pragma once

// MPlug Faust Interpreter Wrapper
//
// Wraps libfaust's interpreter backend to compile and run Faust DSP code.

#include <mplug/mplug_faust.h>

#include <string>
#include <vector>

// Forward declarations
class dsp;
class interpreter_dsp_factory;

namespace mplug::faust
{

// Wrapper for the Faust interpreter
class FaustInterpreter
{
public:
  FaustInterpreter();
  ~FaustInterpreter();

  // Move-only
  FaustInterpreter(FaustInterpreter&&) noexcept;
  FaustInterpreter& operator=(FaustInterpreter&&) noexcept;
  FaustInterpreter(const FaustInterpreter&) = delete;
  FaustInterpreter& operator=(const FaustInterpreter&) = delete;

  // Compile DSP from file
  CompileResult compileFromFile(const std::string& filePath, const std::vector<std::string>& libraryPaths = {});

  // Compile DSP from string
  CompileResult compileFromString(const std::string& name, const std::string& dspCode, const std::vector<std::string>& libraryPaths = {});

  // Create a DSP instance (factory must be compiled first)
  // Returns nullptr if factory is not ready
  dsp* createInstance();

  // Check if factory is ready
  bool hasFactory() const { return mFactory != nullptr; }

  // Destroy factory (and all instances created from it)
  void destroyFactory();

  // Get factory name
  std::string getFactoryName() const;

private:
  interpreter_dsp_factory* mFactory = nullptr;

  // Build argv for Faust compiler
  std::vector<const char*> buildArgv(const std::vector<std::string>& libraryPaths) const;
};

} // namespace mplug::faust
