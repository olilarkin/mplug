# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugSurroundReverb AudioUnit - demonstrates 5.1 surround (6-channel) I/O
  mplug_add_audiounit(MPlugSurroundReverbAUv2
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    FACTORY_NAME MPlugSurroundReverbAUFactory
    IDENTIFIER "com.mplug.surround-reverb"
    MANUFACTURER "MPlg"
    SUBTYPE "srev"
    TYPE "aufx"
    VERSION "1.0.0"
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )

  # MPlugSurroundReverb CLAP - demonstrates 5.1 surround (6-channel) I/O
  mplug_add_clap(MPlugSurroundReverbClap
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    PLUGIN_ID "com.mplug.surround-reverb"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "5.1 surround reverb effect"
    FEATURES "audio-effect" "reverb" "surround"
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )

  # MPlugSurroundReverb VST3 - demonstrates 5.1 surround (6-channel) I/O
  mplug_add_vst3(MPlugSurroundReverbVST3
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    PLUGIN_ID "com.mplug.surround-reverb"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Fx|Reverb"
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )

  # MPlugSurroundReverb Standalone App
  mplug_add_app(MPlugSurroundReverbApp
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    APP_NAME "MPlug Surround Reverb"
    IDENTIFIER "com.mplug.surround-reverb.app"
    VERSION "1.0.0"
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )

  # MPlugSurroundReverb CLI (headless)
  mplug_add_cli(MPlugSurroundReverbCli
    PLUGIN_CLASS MPlugSurroundReverb
    PLUGIN_HEADER src/surround_reverb.h
    SOURCES
      src/surround_reverb.h
      src/surround_reverb.cpp
  )
endif()
