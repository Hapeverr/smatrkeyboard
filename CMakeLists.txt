cmake_minimum_required(VERSION 3.16)

# Custom components live under components/ directory.
# EXTRA_COMPONENT_DIRS tells the build system where to find them.
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/components)

# Let TinyUSB find tusb_config.h — the hid component root is not
# on its dependency chain, so we make it globally visible.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/components/hid)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project(smartkb)
