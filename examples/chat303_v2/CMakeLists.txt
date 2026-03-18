# Fetch Open303 DSP library
include(FetchContent)
FetchContent_Declare(
  open303
  GIT_REPOSITORY https://github.com/RobinSchmidt/Open303.git
  GIT_TAG        main
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(open303)

set(OPEN303_DIR ${open303_SOURCE_DIR}/Source/DSPCode)

# Collect all Open303 sources (including sequencer - needed for internal state)
file(GLOB OPEN303_SOURCES ${OPEN303_DIR}/*.cpp)
file(GLOB OPEN303_HEADERS ${OPEN303_DIR}/*.h)

# Create Open303 library
add_library(Open303 STATIC ${OPEN303_SOURCES} ${OPEN303_HEADERS})
target_include_directories(Open303 PUBLIC ${OPEN303_DIR})
target_compile_features(Open303 PUBLIC cxx_std_17)

# Suppress warnings for third-party code
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
  target_compile_options(Open303 PRIVATE -w)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
  target_compile_options(Open303 PRIVATE /w)
endif()

# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # Chat303 V2 - TB-303 Style Acid Bass Synthesizer with Open303 Engine
  mplug_add_plugin(MPlugChat303V2
    PLUGIN_CLASS Chat303V2
    PLUGIN_HEADER src/chat303_v2.h
    PLUGIN_ID "com.mplug.chat303v2"
    AU_SUBTYPE "c3v2"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "TB-303 style acid bass synthesizer with Open303 engine"
    CLAP_FEATURES "instrument" "synthesizer" "mono"
    VST3_CATEGORY "Instrument|Synth"
    APP_NAME "Chat303 V2"
    SOURCES
      src/chat303_v2.h
      src/chat303_v2.cpp
  )

  # Link Open303 to all plugin targets
  foreach(target_suffix App Clap AUv2 VST3 Cli Python Max)
    if(TARGET MPlugChat303V2${target_suffix})
      target_link_libraries(MPlugChat303V2${target_suffix} PRIVATE Open303)
    endif()
  endforeach()
endif()

# Chat303 V2 WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugChat303V2WClap
    PLUGIN_CLASS Chat303V2
    PLUGIN_HEADER src/chat303_v2.h
    PLUGIN_ID "com.mplug.chat303v2"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "TB-303 style acid bass synthesizer with Open303 engine"
    FEATURES "instrument" "synthesizer" "mono"
    SOURCES
      src/chat303_v2.h
      src/chat303_v2.cpp
  )

  # Link Open303 library
  target_link_libraries(MPlugChat303V2WClap PRIVATE Open303)

  # Open303 needs more memory for wavetables
  target_link_options(MPlugChat303V2WClap PRIVATE -sINITIAL_MEMORY=2mb)

  # Chat303 V2 MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugChat303V2McpApp
      WCLAP_TARGET MPlugChat303V2WClap
      PLUGIN_CLASS Chat303V2
      PLUGIN_HEADER src/chat303_v2.h
      PLUGIN_ID "com.mplug.chat303v2"
      PLUGIN_NAME "Chat303 V2"
      DESCRIPTION "A TB-303 style acid bass synthesizer with authentic Open303 engine, tanh distortion, and stereo delay. Program basslines with notes, accents, and slides."
      FEATURES "instrument" "synthesizer" "mono"
      CUSTOM_UI_DIR ui
    )
  endif()
endif()
