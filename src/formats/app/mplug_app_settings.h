#pragma once

#include "mplug_app_preferences_ui.h"

#include <choc/text/choc_JSON.h>

#include <cstdlib>
#include <fstream>
#include <string>

#if defined(__APPLE__)
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <shlobj.h>
#include <windows.h>
#endif

namespace mplug::app
{

inline std::string getSettingsDirectory(const char* appName)
{
  std::string dir;

#if defined(__APPLE__)
  const char* home = std::getenv("HOME");
  if (!home)
  {
    if (auto* pw = getpwuid(getuid()))
      home = pw->pw_dir;
  }
  if (home)
  {
    dir = std::string(home) + "/Library/Application Support/" + appName;
  }
#elif defined(_WIN32)
  char path[MAX_PATH];
  if (SUCCEEDED(SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, 0, path)))
  {
    dir = std::string(path) + "\\" + appName;
  }
#else
  // Linux: use XDG_CONFIG_HOME or ~/.config
  const char* configHome = std::getenv("XDG_CONFIG_HOME");
  if (configHome)
  {
    dir = std::string(configHome) + "/" + appName;
  }
  else
  {
    const char* home = std::getenv("HOME");
    if (home)
    {
      dir = std::string(home) + "/.config/" + appName;
    }
  }
#endif

  // Create directory if it doesn't exist
  if (!dir.empty())
  {
#if defined(_WIN32)
    CreateDirectoryA(dir.c_str(), nullptr);
#else
    mkdir(dir.c_str(), 0755);
#endif
  }

  return dir;
}

inline std::string getSettingsPath(const char* appName)
{
  auto dir = getSettingsDirectory(appName);
  if (dir.empty())
    return {};

#if defined(_WIN32)
  return dir + "\\audio-settings.json";
#else
  return dir + "/audio-settings.json";
#endif
}

inline void saveAudioSettings(const char* appName, const AudioSettings& settings)
{
  auto path = getSettingsPath(appName);
  if (path.empty())
    return;

  auto json = choc::value::createObject("AudioSettings",
      "outputDeviceID", settings.outputDeviceID,
      "inputDeviceID", settings.inputDeviceID,
      "sampleRate", static_cast<int64_t>(settings.sampleRate),
      "blockSize", static_cast<int64_t>(settings.blockSize),
      "midiInputDevice", settings.midiInputDevice,
      "midiOutputDevice", settings.midiOutputDevice);

  std::ofstream file(path);
  if (file)
  {
    file << choc::json::toString(json, true);
  }
}

inline AudioSettings loadAudioSettings(const char* appName)
{
  AudioSettings settings;

  auto path = getSettingsPath(appName);
  if (path.empty())
    return settings;

  std::ifstream file(path);
  if (!file)
    return settings;

  std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());

  try
  {
    auto json = choc::json::parse(content);

    if (json.hasObjectMember("outputDeviceID"))
      settings.outputDeviceID = std::string(json["outputDeviceID"].getString());
    if (json.hasObjectMember("inputDeviceID"))
      settings.inputDeviceID = std::string(json["inputDeviceID"].getString());
    if (json.hasObjectMember("sampleRate"))
      settings.sampleRate = static_cast<uint32_t>(json["sampleRate"].getInt64());
    if (json.hasObjectMember("blockSize"))
      settings.blockSize = static_cast<uint32_t>(json["blockSize"].getInt64());
    if (json.hasObjectMember("midiInputDevice"))
      settings.midiInputDevice = std::string(json["midiInputDevice"].getString());
    if (json.hasObjectMember("midiOutputDevice"))
      settings.midiOutputDevice = std::string(json["midiOutputDevice"].getString());
  }
  catch (...)
  {
    // Ignore parse errors, use defaults
  }

  return settings;
}

} // namespace mplug::app
