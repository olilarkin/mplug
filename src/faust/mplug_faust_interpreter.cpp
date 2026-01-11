// MPlug Faust Interpreter Implementation

#include "mplug_faust_interpreter.h"

#include <faust/dsp/interpreter-dsp.h>
#include <faust/gui/GUI.h>

#include <algorithm>

// Provide definition for GUI::fGuiList static member required by poly-dsp.h
std::list<GUI*> GUI::fGuiList;

namespace mplug::faust
{

FaustInterpreter::FaustInterpreter() = default;

FaustInterpreter::~FaustInterpreter()
{
  destroyFactory();
}

FaustInterpreter::FaustInterpreter(FaustInterpreter&& other) noexcept
    : mFactory(other.mFactory)
{
  other.mFactory = nullptr;
}

FaustInterpreter& FaustInterpreter::operator=(FaustInterpreter&& other) noexcept
{
  if (this != &other)
  {
    destroyFactory();
    mFactory = other.mFactory;
    other.mFactory = nullptr;
  }
  return *this;
}

std::vector<const char*> FaustInterpreter::buildArgv(const std::vector<std::string>& libraryPaths) const
{
  std::vector<const char*> argv;

  // Add library path arguments
  for (const auto& path : libraryPaths)
  {
    argv.push_back("-I");
    argv.push_back(path.c_str());
  }

  return argv;
}

CompileResult FaustInterpreter::compileFromFile(const std::string& filePath, const std::vector<std::string>& libraryPaths)
{
  CompileResult result;

  // Destroy any existing factory
  destroyFactory();

  // Build arguments
  auto argv = buildArgv(libraryPaths);

  // Compile
  std::string errorMsg;
  mFactory = createInterpreterDSPFactoryFromFile(filePath, static_cast<int>(argv.size()), argv.data(), errorMsg);

  if (mFactory == nullptr)
  {
    result.success = false;
    result.errorMessage = errorMsg;
    return result;
  }

  // Create temporary instance to query metadata
  auto tempDsp = mFactory->createDSPInstance();
  if (tempDsp)
  {
    result.inputCount = tempDsp->getNumInputs();
    result.outputCount = tempDsp->getNumOutputs();
    result.name = mFactory->getName();
    delete tempDsp;
  }

  result.success = true;
  return result;
}

CompileResult FaustInterpreter::compileFromString(const std::string& name, const std::string& dspCode, const std::vector<std::string>& libraryPaths)
{
  CompileResult result;

  // Destroy any existing factory
  destroyFactory();

  // Build arguments
  auto argv = buildArgv(libraryPaths);

  // Compile
  std::string errorMsg;
  mFactory = createInterpreterDSPFactoryFromString(name, dspCode, static_cast<int>(argv.size()), argv.data(), errorMsg);

  if (mFactory == nullptr)
  {
    result.success = false;
    result.errorMessage = errorMsg;
    return result;
  }

  // Create temporary instance to query metadata
  auto tempDsp = mFactory->createDSPInstance();
  if (tempDsp)
  {
    result.inputCount = tempDsp->getNumInputs();
    result.outputCount = tempDsp->getNumOutputs();
    result.name = mFactory->getName();
    delete tempDsp;
  }

  result.success = true;
  return result;
}

dsp* FaustInterpreter::createInstance()
{
  if (mFactory == nullptr)
  {
    return nullptr;
  }
  return mFactory->createDSPInstance();
}

void FaustInterpreter::destroyFactory()
{
  if (mFactory)
  {
    deleteInterpreterDSPFactory(mFactory);
    mFactory = nullptr;
  }
}

std::string FaustInterpreter::getFactoryName() const
{
  if (mFactory)
  {
    return mFactory->getName();
  }
  return "";
}

} // namespace mplug::faust
