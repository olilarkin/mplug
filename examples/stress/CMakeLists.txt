if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  mplug_add_plugin(MPlugStress
    PLUGIN_CLASS MPlugStress
    PLUGIN_HEADER src/mplug_stress.h
    PLUGIN_ID "com.mplug.stress"
    AU_SUBTYPE "strs"
    CLAP_DESCRIPTION "DSP stress test for benchmarking"
    CLAP_FEATURES "audio-effect" "utility" "stereo"
    VST3_CATEGORY "Fx"
    AAX_MANUFACTURER_ID "MPlg"
    AAX_PRODUCT_ID "MPSt"
    AAX_TYPE_ID "strs"
    AAX_CATEGORY "AAX_ePlugInCategory_None"
    APP_NAME "MPlug Stress"
    SOURCES
      src/mplug_stress.h
      src/mplug_stress.cpp
  )
endif()
