add_library(mplug_synth STATIC
  src/mplug_synth.h
  src/mplug_synth.cpp
)

target_link_libraries(mplug_synth
  PRIVATE
    mplug::mplug
)

target_include_directories(mplug_synth
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
