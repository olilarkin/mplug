# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  # Chat303 - TB-303 Style Acid Bass Synthesizer
  mplug_add_plugin(MPlugChat303
    PLUGIN_CLASS Chat303
    PLUGIN_HEADER src/chat303.h
    PLUGIN_ID "com.mplug.chat303"
    AU_SUBTYPE "c303"
    AU_TYPE "aumu"
    CLAP_DESCRIPTION "TB-303 style acid bass synthesizer"
    CLAP_FEATURES "instrument" "synthesizer" "mono"
    VST3_CATEGORY "Instrument|Synth"
    APP_NAME "Chat303"
    SOURCES
      src/chat303.h
      src/chat303.cpp
  )
endif()

# Chat303 WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugChat303WClap
    PLUGIN_CLASS Chat303
    PLUGIN_HEADER src/chat303.h
    PLUGIN_ID "com.mplug.chat303"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "TB-303 style acid bass synthesizer"
    FEATURES "instrument" "synthesizer" "mono"
    SOURCES
      src/chat303.h
      src/chat303.cpp
  )

  # Chat303 MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugChat303McpApp
      WCLAP_TARGET MPlugChat303WClap
      PLUGIN_CLASS Chat303
      PLUGIN_HEADER src/chat303.h
      PLUGIN_ID "com.mplug.chat303"
      PLUGIN_NAME "Chat303"
      DESCRIPTION "A TB-303 style acid bass synthesizer with a 16-step pattern sequencer. Program basslines with notes, accents, and slides."
      FEATURES "instrument" "synthesizer" "mono"
      CUSTOM_UI_DIR ui
    )
  endif()
endif()
