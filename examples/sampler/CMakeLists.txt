# Sampler plugin using sfizz library
# Requires sfizz to be available

if(NOT EMSCRIPTEN AND TARGET sfizz::static)
  include(MPlugPlugin)

  # MPlugSampler - SFZ sampler instrument using sfizz
  mplug_add_plugin(MPlugSampler
    PLUGIN_CLASS MPlugSampler
    PLUGIN_HEADER src/mplug_sampler.h
    PLUGIN_ID "com.mplug.sampler"
    AU_SUBTYPE "smpl"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "An SFZ sampler instrument powered by sfizz"
    CLAP_FEATURES "instrument" "sampler"
    VST3_CATEGORY "Instrument|Sampler"
    APP_NAME "MPlug Sampler"
    SOURCES
      src/mplug_sampler.h
      src/mplug_sampler.cpp
    LINK_LIBRARIES
      sfizz::static
  )
endif()
