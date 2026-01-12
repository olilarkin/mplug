# Faust Bell Example
# Demonstrates an FM bell synthesizer using Faust in MPlug

# This example requires Faust support to be enabled
if(NOT MPLUG_ENABLE_FAUST)
  message(STATUS "Skipping faust_bell example (MPLUG_ENABLE_FAUST is OFF)")
  return()
endif()

include(MPlugFaust)

# Check if Faust is actually available (development mode requires libfaust)
if(NOT FAUST_LIBRARY OR NOT FAUST_INCLUDE_DIR)
  message(STATUS "Skipping faust_bell example (libfaust not found)")
  message(STATUS "  To build this example, install Faust or set FAUST_LIBRARY and FAUST_INCLUDE_DIR")
  return()
endif()

mplug_add_faust_plugin(FaustBell
  DSP_FILE src/faust_bell.dsp
  PLUGIN_ID "com.mplug.faustbell"
  AU_SUBTYPE "fbel"
  AUV3_SUBTYPE "fbl3"
  AU_TYPE "aumu"
  MODE DEVELOPMENT
  MAX_PARAMETERS 32
  INPUT_CHANNELS 0
  OUTPUT_CHANNELS 2
  CLAP_DESCRIPTION "An FM bell synthesizer"
  CLAP_FEATURES "instrument" "synthesizer"
  VST3_CATEGORY "Instrument|Synth"
  APP_NAME "MPlug Faust Bell"
  VENDOR "MPlug"
  VERSION "1.0.0"
)
