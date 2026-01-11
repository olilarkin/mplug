# Faust Effect Example
# Demonstrates Faust DSP integration in MPlug

# This example requires Faust support to be enabled
if(NOT MPLUG_ENABLE_FAUST)
  message(STATUS "Skipping faust_effect example (MPLUG_ENABLE_FAUST is OFF)")
  return()
endif()

include(MPlugFaust)

# Check if Faust is actually available (development mode requires libfaust)
if(NOT FAUST_LIBRARY OR NOT FAUST_INCLUDE_DIR)
  message(STATUS "Skipping faust_effect example (libfaust not found)")
  message(STATUS "  To build this example, install Faust or set FAUST_LIBRARY and FAUST_INCLUDE_DIR")
  return()
endif()

mplug_add_faust_plugin(FaustEffect
  DSP_FILE src/faust_effect.dsp
  PLUGIN_ID "com.mplug.fausteffect"
  AU_SUBTYPE "fxEf"
  AUV3_SUBTYPE "fxE3"
  MODE DEVELOPMENT
  MAX_PARAMETERS 32
  CLAP_DESCRIPTION "A simple Faust effect demonstrating Faust integration"
  CLAP_FEATURES "audio-effect" "filter" "distortion"
  VST3_CATEGORY "Fx|Filter"
  APP_NAME "MPlug Faust Effect"
  VENDOR "MPlug"
  VERSION "1.0.0"
)
