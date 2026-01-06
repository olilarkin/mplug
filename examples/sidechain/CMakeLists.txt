# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # MPlugSidechainCompressor - Demonstrates multi-bus input (main + sidechain)
  mplug_add_plugin(MPlugSidechainCompressor
    PLUGIN_CLASS MPlugSidechainCompressor
    PLUGIN_HEADER src/sidechain_compressor.h
    PLUGIN_ID "com.mplug.sidechain-compressor"
    AU_SUBTYPE "scmp"
    CLAP_DESCRIPTION "Compressor with sidechain input"
    CLAP_FEATURES "audio-effect" "compressor" "stereo"
    VST3_CATEGORY "Fx|Dynamics"
    APP_NAME "MPlug Sidechain Compressor"
    SOURCES
      src/sidechain_compressor.h
      src/sidechain_compressor.cpp
  )
endif()
