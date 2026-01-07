# MPlugPython.cmake
# CMake module for creating Python module bindings using nanobind

include(FetchContent)

# Find Python first - nanobind expects Python (not Python3) variables
# Using both for maximum compatibility
find_package(Python 3.8 COMPONENTS Interpreter Development QUIET)

# Fetch nanobind if Python is available
if(Python_FOUND AND Python_Development_FOUND)
  message(STATUS "Python found: ${Python_EXECUTABLE} (${Python_VERSION})")
  message(STATUS "Python include: ${Python_INCLUDE_DIRS}")

  # Check if nanobind is already available as a submodule
  if(EXISTS "${MPLUG_SOURCE_DIR}/modules/nanobind/CMakeLists.txt")
    add_subdirectory(${MPLUG_SOURCE_DIR}/modules/nanobind EXCLUDE_FROM_ALL)
    set(NANOBIND_FOUND TRUE)
  else()
    # Fetch nanobind from GitHub
    FetchContent_Declare(
      nanobind
      GIT_REPOSITORY https://github.com/wjakob/nanobind.git
      GIT_TAG        v2.4.0
      GIT_SHALLOW    TRUE
    )

    FetchContent_MakeAvailable(nanobind)

    set(NANOBIND_FOUND TRUE)
  endif()
else()
  if(NOT Python_FOUND)
    message(STATUS "Python not found - Python module targets will be disabled")
  elseif(NOT Python_Development_FOUND)
    message(STATUS "Python development headers not found - Python module targets will be disabled")
  endif()
  set(NANOBIND_FOUND FALSE)
endif()

# Function to create a Python module from an mplug plugin
#
# Usage:
#   mplug_add_python(target_name
#     PLUGIN_CLASS MPlugGain
#     PLUGIN_HEADER src/mplug_gain.h
#     MODULE_NAME mplug_gain         # Optional, defaults to lowercase plugin class
#     SOURCES src/mplug_gain.cpp     # Additional source files
#   )
#
# Creates a Python module that can be imported and used like:
#   import mplug_gain
#   plugin = mplug_gain.Plugin()
#   plugin.prepare(48000.0, 512)
#   plugin.set_parameter_value(0, -6.0)
#   plugin.process(input_array, output_array)
#
function(mplug_add_python target_name)
  # Skip if Python/nanobind not available
  if(NOT Python_FOUND)
    message(STATUS "Skipping ${target_name}: Python not found")
    return()
  endif()

  if(NOT NANOBIND_FOUND)
    message(STATUS "Skipping ${target_name}: nanobind not available")
    return()
  endif()

  cmake_parse_arguments(PYTHON
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;MODULE_NAME"
    "SOURCES"
    ${ARGN}
  )

  if(NOT PYTHON_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_python: PLUGIN_CLASS is required")
  endif()

  if(NOT PYTHON_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_python: PLUGIN_HEADER is required (e.g., src/mplug_gain.h)")
  endif()

  # Default module name to lowercase plugin class
  if(NOT PYTHON_MODULE_NAME)
    string(TOLOWER "${PYTHON_PLUGIN_CLASS}" PYTHON_MODULE_NAME)
  endif()

  # Generate the Python module entry point source file
  set(PYTHON_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_python_entry.cpp")
  file(WRITE "${PYTHON_ENTRY_FILE}"
"// Auto-generated Python module entry point for ${PYTHON_PLUGIN_CLASS}
#include \"${PYTHON_PLUGIN_HEADER}\"
#include \"mplug_python_main.h\"

MPLUG_PYTHON_MODULE(${PYTHON_MODULE_NAME}, ${PYTHON_PLUGIN_CLASS})
")

  # Create the Python module using nanobind
  nanobind_add_module(${target_name}
    ${PYTHON_SOURCES}
    ${PYTHON_ENTRY_FILE}
  )

  # Set the output name to match the module name
  set_target_properties(${target_name} PROPERTIES
    OUTPUT_NAME "${PYTHON_MODULE_NAME}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/python"
  )

  # Add include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/python
  )

  # Link dependencies
  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Compile definitions
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_PYTHON=1
  )

  # Install the module to Python site-packages (optional)
  # Users can also just copy the .so/.pyd file or add the output directory to PYTHONPATH

  message(STATUS "Python module ${PYTHON_MODULE_NAME} will be built as ${target_name}")
endfunction()

# Alternative function that uses a custom class name in Python
#
# Usage:
#   mplug_add_python_named(target_name
#     PLUGIN_CLASS MPlugGain
#     PLUGIN_HEADER src/mplug_gain.h
#     MODULE_NAME mplug_gain
#     PYTHON_CLASS_NAME Gain        # The class will be named "Gain" instead of "Plugin"
#     SOURCES src/mplug_gain.cpp
#   )
#
function(mplug_add_python_named target_name)
  # Skip if Python/nanobind not available
  if(NOT Python_FOUND)
    message(STATUS "Skipping ${target_name}: Python not found")
    return()
  endif()

  if(NOT NANOBIND_FOUND)
    message(STATUS "Skipping ${target_name}: nanobind not available")
    return()
  endif()

  cmake_parse_arguments(PYTHON
    ""
    "PLUGIN_CLASS;PLUGIN_HEADER;MODULE_NAME;PYTHON_CLASS_NAME"
    "SOURCES"
    ${ARGN}
  )

  if(NOT PYTHON_PLUGIN_CLASS)
    message(FATAL_ERROR "mplug_add_python_named: PLUGIN_CLASS is required")
  endif()

  if(NOT PYTHON_PLUGIN_HEADER)
    message(FATAL_ERROR "mplug_add_python_named: PLUGIN_HEADER is required")
  endif()

  if(NOT PYTHON_PYTHON_CLASS_NAME)
    message(FATAL_ERROR "mplug_add_python_named: PYTHON_CLASS_NAME is required")
  endif()

  # Default module name to lowercase plugin class
  if(NOT PYTHON_MODULE_NAME)
    string(TOLOWER "${PYTHON_PLUGIN_CLASS}" PYTHON_MODULE_NAME)
  endif()

  # Generate the Python module entry point source file
  set(PYTHON_ENTRY_FILE "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_python_entry.cpp")
  file(WRITE "${PYTHON_ENTRY_FILE}"
"// Auto-generated Python module entry point for ${PYTHON_PLUGIN_CLASS}
#include \"${PYTHON_PLUGIN_HEADER}\"
#include \"mplug_python_main.h\"

MPLUG_PYTHON_MODULE_NAMED(${PYTHON_MODULE_NAME}, ${PYTHON_PLUGIN_CLASS}, ${PYTHON_PYTHON_CLASS_NAME})
")

  # Create the Python module using nanobind
  nanobind_add_module(${target_name}
    ${PYTHON_SOURCES}
    ${PYTHON_ENTRY_FILE}
  )

  # Set the output name to match the module name
  set_target_properties(${target_name} PROPERTIES
    OUTPUT_NAME "${PYTHON_MODULE_NAME}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out/python"
  )

  # Add include paths
  target_include_directories(${target_name}
    PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}
      ${MPLUG_SOURCE_DIR}/include
      ${MPLUG_SOURCE_DIR}/src/formats/python
  )

  # Link dependencies
  target_link_libraries(${target_name}
    PRIVATE
      choc
  )

  # Compile definitions
  target_compile_definitions(${target_name}
    PRIVATE
      MPLUG_BUILDING_PYTHON=1
  )

  message(STATUS "Python module ${PYTHON_MODULE_NAME} will be built as ${target_name}")
endfunction()
