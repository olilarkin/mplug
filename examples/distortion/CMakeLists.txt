# Native plugin formats (skip when building WCLAP with Emscripten)
if(NOT EMSCRIPTEN)
  include(MPlugPlugin)

  mplug_add_plugin(MPlugDistortion
    PLUGIN_CLASS MPlugDistortion
    PLUGIN_HEADER src/mplug_distortion.h
    PLUGIN_ID "com.mplug.distortion"
    AU_SUBTYPE "dstr"
    CLAP_DESCRIPTION "A versatile distortion plugin with multiple algorithms"
    CLAP_FEATURES "audio-effect" "distortion" "stereo"
    APP_NAME "MPlug Distortion"
    SOURCES
      src/mplug_distortion.h
      src/mplug_distortion.cpp
  )
endif()

# MPlugDistortion WCLAP (WebAssembly)
if(MPLUG_BUILD_WCLAP)
  include(MPlugWClap)

  mplug_add_wclap(MPlugDistortionWClap
    PLUGIN_CLASS MPlugDistortion
    PLUGIN_HEADER src/mplug_distortion.h
    PLUGIN_ID "com.mplug.distortion"
    VENDOR "MPlug"
    VERSION "1.0.0"
    DESCRIPTION "A versatile distortion plugin with multiple algorithms"
    FEATURES "audio-effect" "distortion" "stereo"
    SOURCES
      src/mplug_distortion.h
      src/mplug_distortion.cpp
  )

  # MPlugDistortion MCP App (requires WCLAP)
  if(MPLUG_BUILD_MCP_APP)
    include(MPlugMcpApp)

    mplug_add_mcp_app(MPlugDistortionMcpApp
      WCLAP_TARGET MPlugDistortionWClap
      PLUGIN_CLASS MPlugDistortion
      PLUGIN_HEADER src/mplug_distortion.h
      PLUGIN_ID "com.mplug.distortion"
      PLUGIN_NAME "MPlug Distortion"
      DESCRIPTION "A versatile distortion plugin with multiple algorithms"
      FEATURES "audio-effect" "distortion" "stereo"
    )
  endif()
endif()
