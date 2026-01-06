# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugApp)
  include(MPlugAudioUnit)
  include(MPlugClap)
  include(MPlugCli)
  include(MPlugVST3)

  # MPlugSidechainCompressor AudioUnit - demonstrates multi-bus input (main + sidechain)
  mplug_add_audiounit(MPlugSidechainCompressorAUv2
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    FACTORY_NAME MPlugSidechainCompressorAUFactory
    IDENTIFIER "com.mplug.sidechain"
    MANUFACTURER "MPlg"
    SUBTYPE "scmp"
    TYPE "aufx"
    VERSION "1.0.0"
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )

  # MPlugSidechainCompressor CLAP - demonstrates multi-bus input (main + sidechain)
  mplug_add_clap(MPlugSidechainCompressorClap
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    PLUGIN_ID "com.mplug.sidechain-compressor"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "Compressor with sidechain input"
    FEATURES "audio-effect" "compressor" "stereo"
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )

  # MPlugSidechainCompressor VST3 - demonstrates multi-bus input (main + sidechain)
  mplug_add_vst3(MPlugSidechainCompressorVST3
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    PLUGIN_ID "com.mplug.sidechain-compressor"
    VENDOR "MPlug"
    VERSION "1.0.0"
    CATEGORY "Fx|Dynamics"
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )

  # MPlugSidechainCompressor Standalone App
  mplug_add_app(MPlugSidechainCompressorApp
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    APP_NAME "MPlug Sidechain Compressor"
    IDENTIFIER "com.mplug.sidechain-compressor.app"
    VERSION "1.0.0"
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )

  # MPlugSidechainCompressor CLI (headless)
  mplug_add_cli(MPlugSidechainCompressorCli
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )
endif()
