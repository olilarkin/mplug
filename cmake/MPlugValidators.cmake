# MPlugValidators.cmake
# Build plugin validators for testing
#
# Usage:
#   cmake -B build -DMPLUG_BUILD_VALIDATORS=ON
#
# Validators built:
#   - vstvalidator: Always built (uses VST3 SDK)
#   - clap-validator: Built if Rust toolchain is available
#
# Output:
#   build/tools/vstvalidator[.exe]
#   build/tools/clap-validator[.exe]

option(MPLUG_BUILD_VALIDATORS "Build plugin validators" OFF)

if(NOT MPLUG_BUILD_VALIDATORS)
  return()
endif()

#------------------------------------------------------------------------------
# VST3 Validator (always built)
#------------------------------------------------------------------------------
set(VST3_SDK_DIR "${MPLUG_SOURCE_DIR}/modules/vst3sdk")

if(NOT EXISTS "${VST3_SDK_DIR}/pluginterfaces")
  message(WARNING "[MPlug] VST3 SDK not found. Run 'git submodule update --init --recursive'")
else()
  # Build VST3 hosting library (required by validator)
  if(NOT TARGET mplug_vst3_hosting)
    set(VST3_HOSTING_SOURCES
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/hostclasses.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/parameterchanges.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/pluginterfacesupport.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/processdata.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/eventlist.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/connectionproxy.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/module.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/plugprovider.cpp
      ${VST3_SDK_DIR}/public.sdk/source/common/memorystream.cpp
      ${VST3_SDK_DIR}/public.sdk/source/common/commonstringconvert.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/utility/stringconvert.cpp
      ${VST3_SDK_DIR}/public.sdk/source/vst/vstpresetfile.cpp
      ${VST3_SDK_DIR}/base/source/fbuffer.cpp
    )

    # Platform-specific module loader and thread checker
    if(APPLE)
      list(APPEND VST3_HOSTING_SOURCES
        ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/module_mac.mm
        ${VST3_SDK_DIR}/public.sdk/source/common/threadchecker_mac.mm
      )
    elseif(WIN32)
      list(APPEND VST3_HOSTING_SOURCES
        ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/module_win32.cpp
        ${VST3_SDK_DIR}/public.sdk/source/common/threadchecker_win32.cpp
      )
    else()
      list(APPEND VST3_HOSTING_SOURCES
        ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/module_linux.cpp
        ${VST3_SDK_DIR}/public.sdk/source/common/threadchecker_linux.cpp
      )
    endif()

    add_library(mplug_vst3_hosting STATIC ${VST3_HOSTING_SOURCES})

    target_include_directories(mplug_vst3_hosting
      PUBLIC
        ${VST3_SDK_DIR}
        ${VST3_SDK_DIR}/pluginterfaces
        ${VST3_SDK_DIR}/public.sdk
        ${VST3_SDK_DIR}/public.sdk/source
        ${VST3_SDK_DIR}/base
    )

    target_compile_features(mplug_vst3_hosting PUBLIC cxx_std_17)
    target_compile_definitions(mplug_vst3_hosting PUBLIC RELEASE=1)

    # Disable char8_t to avoid C++20 u8 string literal issues with VST3 SDK
    if(MSVC)
      target_compile_options(mplug_vst3_hosting PRIVATE /Zc:char8_t-)
    else()
      target_compile_options(mplug_vst3_hosting PRIVATE -fno-char8_t)
    endif()

    if(APPLE)
      target_link_libraries(mplug_vst3_hosting PUBLIC "-framework Cocoa" "-framework CoreFoundation")
      set_source_files_properties(
        ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/module_mac.mm
        PROPERTIES COMPILE_FLAGS "-fobjc-arc"
      )
    endif()

    target_link_libraries(mplug_vst3_hosting PUBLIC mplug_vst3_sdk)
  endif()

  # VST3 Validator executable
  set(VST3_VALIDATOR_SOURCES
    ${VST3_SDK_DIR}/public.sdk/source/main/moduleinit.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/moduleinfo/moduleinfoparser.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/connectionproxytest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/eventlisttest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/hostclassestest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/parameterchangestest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/pluginterfacesupporttest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/hosting/test/processdatatest.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/busactivation.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/busconsistency.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/businvalidindex.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/checkaudiobusarrangement.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/scanbusses.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/bus/sidechainarrangement.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/editorclasses.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/midilearn.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/midimapping.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/plugcompat.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/scanparameters.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/suspendresume.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/general/terminit.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/noteexpression/keyswitch.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/noteexpression/noteexpression.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/automation.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/process.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/processcontextrequirements.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/processformat.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/processinputoverwriting.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/processtail.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/processthreaded.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/silenceflags.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/silenceprocessing.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/speakerarrangement.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/processing/variableblocksize.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/state/bypasspersistence.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/state/invalidstatetransition.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/state/repeatidenticalstatetransition.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/state/validstatetransition.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/testbase.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/unit/checkunitstructure.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/unit/scanprograms.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/unit/scanunits.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/testsuite/vsttestsuite.cpp
    ${VST3_SDK_DIR}/public.sdk/source/vst/utility/testing.cpp
    ${VST3_SDK_DIR}/public.sdk/samples/vst-hosting/validator/source/main.cpp
    ${VST3_SDK_DIR}/public.sdk/samples/vst-hosting/validator/source/usediids.cpp
    ${VST3_SDK_DIR}/public.sdk/samples/vst-hosting/validator/source/validator.cpp
  )

  add_executable(vstvalidator ${VST3_VALIDATOR_SOURCES})

  target_include_directories(vstvalidator PRIVATE
    ${VST3_SDK_DIR}/public.sdk/samples/vst-hosting/validator/source
  )

  target_compile_features(vstvalidator PRIVATE cxx_std_17)
  target_link_libraries(vstvalidator PRIVATE mplug_vst3_hosting)

  set_target_properties(vstvalidator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/tools"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/tools"
  )

  if(APPLE)
    find_library(COCOA_FRAMEWORK Cocoa)
    target_link_libraries(vstvalidator PRIVATE ${COCOA_FRAMEWORK})
  endif()

  message(STATUS "[MPlug] VST3 validator: enabled")
endif()

#------------------------------------------------------------------------------
# CLAP Validator (requires Rust toolchain)
#------------------------------------------------------------------------------
set(CLAP_VALIDATOR_DIR "${MPLUG_SOURCE_DIR}/modules/clap-validator")

if(NOT EXISTS "${CLAP_VALIDATOR_DIR}/Cargo.toml")
  message(STATUS "[MPlug] CLAP validator: skipped (submodule not found)")
else()
  # Check if Rust/Cargo is available
  find_program(CARGO_EXECUTABLE cargo)

  if(NOT CARGO_EXECUTABLE)
    message(STATUS "[MPlug] CLAP validator: skipped (Rust toolchain not found)")
  else()
    message(STATUS "[MPlug] CLAP validator: enabled (found ${CARGO_EXECUTABLE})")

    # Determine Cargo build profile
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
      set(CARGO_BUILD_TYPE "debug")
      set(CARGO_BUILD_FLAG "")
    else()
      set(CARGO_BUILD_TYPE "release")
      set(CARGO_BUILD_FLAG "--release")
    endif()

    # Output executable name
    if(WIN32)
      set(CLAP_VALIDATOR_EXE "clap-validator.exe")
    else()
      set(CLAP_VALIDATOR_EXE "clap-validator")
    endif()

    # Cargo target directory inside build folder
    set(CARGO_TARGET_DIR "${CMAKE_BINARY_DIR}/cargo-target")

    # Add custom target to build clap-validator
    add_custom_target(clap-validator ALL
      COMMAND ${CARGO_EXECUTABLE} build ${CARGO_BUILD_FLAG} --target-dir "${CARGO_TARGET_DIR}"
      COMMAND ${CMAKE_COMMAND} -E copy
        "${CARGO_TARGET_DIR}/${CARGO_BUILD_TYPE}/${CLAP_VALIDATOR_EXE}"
        "${CMAKE_BINARY_DIR}/tools/${CLAP_VALIDATOR_EXE}"
      WORKING_DIRECTORY "${CLAP_VALIDATOR_DIR}"
      COMMENT "[MPlug] Building CLAP validator with Cargo"
      VERBATIM
    )

    # Create tools directory
    add_custom_command(TARGET clap-validator PRE_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/tools"
    )
  endif()
endif()

#------------------------------------------------------------------------------
# Summary
#------------------------------------------------------------------------------
message(STATUS "[MPlug] Validators output: ${CMAKE_BINARY_DIR}/tools/")
