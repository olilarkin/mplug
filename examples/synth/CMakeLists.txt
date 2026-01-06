# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugSynth AudioUnit (Instrument)
  mplug_add_audiounit(MPlugSynthAUv2
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    FACTORY_NAME MPlugSynthAUFactory
    IDENTIFIER "com.mplug.synth"
    MANUFACTURER "MPlg"
    SUBTYPE "synt"
    TYPE "aumu"
    VERSION "1.0.0"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )

  # MPlugSynth CLAP (Instrument)
  mplug_add_clap(MPlugSynthClap
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    PLUGIN_ID "com.mplug.synth"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A simple synthesizer instrument"
    FEATURES "instrument" "synthesizer"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )

  # MPlugSynth VST3 (Instrument)
  mplug_add_vst3(MPlugSynthVST3
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    PLUGIN_ID "com.mplug.synth"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Instrument|Synth"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )

  # MPlugSynth Standalone App
  mplug_add_app(MPlugSynthApp
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    APP_NAME "MPlug Synth"
    IDENTIFIER "com.mplug.synth.app"
    VERSION "1.0.0"
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )

  # MPlugSynth CLI (headless)
  mplug_add_cli(MPlugSynthCli
    PLUGIN_CLASS MPlugSynth
    PLUGIN_HEADER src/mplug_synth.h
    SOURCES
      src/mplug_synth.h
      src/mplug_synth.cpp
  )
endif()
