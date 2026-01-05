include(MPlugAudioUnit)
include(MPlugClap)

# MPlugMonoToStereo AudioUnit - demonstrates N-M channel configuration
mplug_add_audiounit(MPlugMonoToStereo
  PLUGIN_CLASS MPlugMonoToStereo
  PLUGIN_HEADER src/mplug_mono_stereo.h
  FACTORY_NAME MPlugMonoToStereoAUFactory
  IDENTIFIER "com.mplug.mono_stereo"
  MANUFACTURER "MPlg"
  SUBTYPE "m2st"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/mplug_mono_stereo.h
    src/mplug_mono_stereo.cpp
)

# MPlugMonoToStereo CLAP - demonstrates N-M channel configuration
mplug_add_clap(MPlugMonoToStereoClap
  PLUGIN_CLASS MPlugMonoToStereo
  PLUGIN_HEADER src/mplug_mono_stereo.h
  PLUGIN_ID "com.mplug.mono-to-stereo"
  VENDOR "MPlug"
  VERSION "1.0.0"
  DESCRIPTION "Mono to stereo converter"
  FEATURES "audio-effect" "utility" "mono" "stereo"
  SOURCES
    src/mplug_mono_stereo.h
    src/mplug_mono_stereo.cpp
)
