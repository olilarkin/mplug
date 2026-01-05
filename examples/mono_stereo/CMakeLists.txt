include(MPlugAudioUnit)

# MonoToStereo AudioUnit - demonstrates N-M channel configuration
mplug_add_audiounit(MonoToStereo
  PLUGIN_CLASS MonoToStereo
  FACTORY_NAME MonoToStereoAUFactory
  IDENTIFIER "com.mplug.mono_stereo"
  MANUFACTURER "MPlg"
  SUBTYPE "m2st"
  TYPE "aufx"
  VERSION "1.0.0"
  SOURCES
    src/mplug_mono_stereo.h
    src/mplug_mono_stereo.cpp
    src/mplug_mono_stereo_au.mm
)
