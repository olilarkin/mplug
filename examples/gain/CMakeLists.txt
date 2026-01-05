add_library(mplug_gain STATIC
  src/mplug_gain.h
  src/mplug_gain.cpp
)

target_link_libraries(mplug_gain
  PRIVATE
    mplug::mplug
)

target_include_directories(mplug_gain
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
