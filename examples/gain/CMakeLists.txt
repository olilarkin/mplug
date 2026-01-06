# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # Platform-specific editor sources and frameworks
  if(APPLE)
    set(MPLUG_GAIN_EDITOR_SOURCES src/mplug_gain_editor_mac.mm)
    find_library(APPKIT_FRAMEWORK AppKit REQUIRED)
    find_library(COCOA_FRAMEWORK Cocoa REQUIRED)
    set(MPLUG_GAIN_EDITOR_LIBS ${APPKIT_FRAMEWORK} ${COCOA_FRAMEWORK})
  elseif(WIN32)
    set(MPLUG_GAIN_EDITOR_SOURCES src/mplug_gain_editor_win.cpp)
    set(MPLUG_GAIN_EDITOR_LIBS)
  else()
    set(MPLUG_GAIN_EDITOR_SOURCES)
    set(MPLUG_GAIN_EDITOR_LIBS)
  endif()

  # MPlugGain AudioUnit
  mplug_add_audiounit(MPlugGainAUv2
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    FACTORY_NAME MPlugGainAUFactory
    IDENTIFIER "com.mplug.gain"
    MANUFACTURER "MPlg"
    SUBTYPE "gain"
    TYPE "aufx"
    VERSION "1.0.0"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
      ${MPLUG_GAIN_EDITOR_SOURCES}
  )
  if(MPLUG_GAIN_EDITOR_LIBS)
    target_link_libraries(MPlugGainAUv2 PRIVATE ${MPLUG_GAIN_EDITOR_LIBS})
  endif()

  # MPlugGain CLAP
  mplug_add_clap(MPlugGainClap
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    PLUGIN_ID "com.mplug.gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A simple stereo gain plugin"
    FEATURES "audio-effect" "utility" "stereo"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
      ${MPLUG_GAIN_EDITOR_SOURCES}
  )
  if(MPLUG_GAIN_EDITOR_LIBS)
    target_link_libraries(MPlugGainClap PRIVATE ${MPLUG_GAIN_EDITOR_LIBS})
  endif()

  # MPlugGain VST3
  mplug_add_vst3(MPlugGainVST3
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    PLUGIN_ID "com.mplug.gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Fx"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
      ${MPLUG_GAIN_EDITOR_SOURCES}
  )
  if(MPLUG_GAIN_EDITOR_LIBS)
    target_link_libraries(MPlugGainVST3 PRIVATE ${MPLUG_GAIN_EDITOR_LIBS})
  endif()

  # MPlugGain Standalone App
  mplug_add_app(MPlugGainApp
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    APP_NAME "MPlug Gain"
    IDENTIFIER "com.mplug.gain.app"
    VERSION "1.0.0"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
      ${MPLUG_GAIN_EDITOR_SOURCES}
  )
  if(TARGET MPlugGainApp AND MPLUG_GAIN_EDITOR_LIBS)
    target_link_libraries(MPlugGainApp PRIVATE ${MPLUG_GAIN_EDITOR_LIBS})
  endif()

  # MPlugGain CLI (headless)
  mplug_add_cli(MPlugGainCli
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
  )
endif()

# MPlugGain WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  mplug_add_wclap(MPlugGainWClap
    PLUGIN_CLASS MPlugGain
    PLUGIN_HEADER src/mplug_gain.h
    PLUGIN_ID "com.mplug.gain"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A simple stereo gain plugin"
    FEATURES "audio-effect" "utility" "stereo"
    SOURCES
      src/mplug_gain.h
      src/mplug_gain.cpp
  )
endif()
