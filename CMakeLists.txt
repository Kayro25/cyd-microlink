cmake_minimum_required(VERSION 3.16)

# Keep MicroLink as the upstream component; the CYD application is a thin
# consumer so upstream protocol updates remain easy to merge.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(microlink_cyd)
