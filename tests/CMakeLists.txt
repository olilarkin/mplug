include(CTest)
include(Catch)

add_executable(mplug_tests
  mplug_plugin_test.cpp
  mplug_types_test.cpp
  mplug_plugin_helpers_test.cpp
  mplug_dsp_test.cpp
  mplug_parameter_format_test.cpp
  mplug_examples_test.cpp
  mplug_arpeggiator_test.cpp
  mplug_state_test.cpp
  mplug_sample_type_test.cpp
  mplug_mcp_server_test.cpp
  mplug_max_support_test.cpp

  # Example plugin implementations for testing
  ${CMAKE_SOURCE_DIR}/examples/gain/src/mplug_gain.cpp
  ${CMAKE_SOURCE_DIR}/examples/synth/src/mplug_synth.cpp
  ${CMAKE_SOURCE_DIR}/examples/mono_stereo/src/mplug_mono_stereo.cpp
  ${CMAKE_SOURCE_DIR}/examples/sidechain/src/sidechain_compressor.cpp
  ${CMAKE_SOURCE_DIR}/examples/midi_arp/src/midi_arpeggiator.cpp
)

target_link_libraries(mplug_tests
  PRIVATE
    mplug::mplug
    Catch2::Catch2WithMain
)

# Include example directories for testing
target_include_directories(mplug_tests
  PRIVATE
    ${CMAKE_SOURCE_DIR}/examples/gain/src
    ${CMAKE_SOURCE_DIR}/examples/synth/src
    ${CMAKE_SOURCE_DIR}/examples/mono_stereo/src
    ${CMAKE_SOURCE_DIR}/examples/sidechain/src
    ${CMAKE_SOURCE_DIR}/examples/midi_arp/src
    ${CMAKE_SOURCE_DIR}/examples/multichannel_gain/src
    ${CMAKE_SOURCE_DIR}/src/formats/cli
    ${CMAKE_SOURCE_DIR}/src/formats/max
)

# Listing the tests means running the test executable. When it is built for a
# different architecture than the build machine (e.g. ARM64 on an x64 host), do
# that when ctest runs instead of as a post-build step.
if(CMAKE_CROSSCOMPILING OR NOT CMAKE_SYSTEM_PROCESSOR STREQUAL CMAKE_HOST_SYSTEM_PROCESSOR)
  catch_discover_tests(mplug_tests DISCOVERY_MODE PRE_TEST)
else()
  catch_discover_tests(mplug_tests)
endif()
