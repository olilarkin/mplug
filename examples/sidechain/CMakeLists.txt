include(MPlugAudioUnit)
include(MPlugClap)

# SidechainCompressor AudioUnit - demonstrates multi-bus input (main + sidechain)
mplug_add_audiounit(SidechainCompressor
  PLUGIN_CLASS SidechainCompressor
  PLUGIN_HEADER src/sidechain_compressor.h
  FACTORY_NAME SidechainCompressorAUFactory
  IDENTIFIER "com.mplug.sidechain"
  MANUFACTURER "MPlg"
  SUBTYPE "scmp"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/sidechain_compressor.h
    src/sidechain_compressor.cpp
)

# SidechainCompressor CLAP - demonstrates multi-bus input (main + sidechain)
mplug_add_clap(SidechainCompressorClap
  PLUGIN_CLASS SidechainCompressor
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
