include(MPlugAudioUnit)

# SidechainCompressor AudioUnit - demonstrates multi-bus input (main + sidechain)
mplug_add_audiounit(SidechainCompressor
  PLUGIN_CLASS SidechainCompressor
  FACTORY_NAME SidechainCompressorAUFactory
  IDENTIFIER "com.mplug.sidechain"
  MANUFACTURER "MPlg"
  SUBTYPE "scmp"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/sidechain_compressor.h
    src/sidechain_compressor.cpp
    src/sidechain_compressor_au.mm
)
