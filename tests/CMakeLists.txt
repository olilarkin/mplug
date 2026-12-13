include(CTest)
include(Catch)

add_executable(mplug_tests
  mplug_plugin_test.cpp
  mplug_types_test.cpp
  mplug_midi_test.cpp
  mplug_plugin_helpers_test.cpp
  mplug_dsp_test.cpp
  mplug_parameter_format_test.cpp
  mplug_examples_test.cpp
  mplug_arpeggiator_test.cpp
  mplug_state_test.cpp
  mplug_sample_type_test.cpp
  mplug_mcp_server_test.cpp
  mplug_max_support_test.cpp
  mplug_transport_test.cpp
  mplug_automation_test.cpp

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
    ${CMAKE_SOURCE_DIR}/src/formats/clap
    ${CMAKE_SOURCE_DIR}/src/formats/cli
    ${CMAKE_SOURCE_DIR}/src/formats/max
    ${CMAKE_SOURCE_DIR}/modules/clap/include
)

# Listing the tests means running the test executable. Do that when ctest runs
# rather than as a post-build step, so builds for another architecture than the
# build machine (e.g. ARM64 on an x64 host) still succeed.
#
# Clang's AddressSanitizer on Windows needs its runtime DLL at load time. It lives in
# the compiler's resource directory, which is not on PATH, so point the tests at it.
set(MPLUG_TEST_DL_PATHS "")
if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_FLAGS MATCHES "-fsanitize=address")
  execute_process(
    COMMAND ${CMAKE_CXX_COMPILER} -print-file-name=clang_rt.asan_dynamic-x86_64.dll
    OUTPUT_VARIABLE MPLUG_ASAN_RUNTIME
    OUTPUT_STRIP_TRAILING_WHITESPACE
  )
  if(EXISTS "${MPLUG_ASAN_RUNTIME}")
    get_filename_component(MPLUG_ASAN_RUNTIME_DIR "${MPLUG_ASAN_RUNTIME}" DIRECTORY)
    set(MPLUG_TEST_DL_PATHS DL_PATHS "${MPLUG_ASAN_RUNTIME_DIR}")
  endif()
endif()

catch_discover_tests(mplug_tests DISCOVERY_MODE PRE_TEST ${MPLUG_TEST_DL_PATHS})
