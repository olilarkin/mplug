include(CTest)
include(Catch)

add_executable(mplug_tests
  mplug_plugin_test.cpp
)

target_link_libraries(mplug_tests
  PRIVATE
    mplug::mplug
    Catch2::Catch2WithMain
)

catch_discover_tests(mplug_tests)
