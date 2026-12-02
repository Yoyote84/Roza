cmake_minimum_required(VERSION 3.16)

# Replace the ESP-IDF second-stage entry-point component with AppStation's
# isolated selector. This directory is not discovered automatically.
set(EXTRA_COMPONENT_DIRS "bootloader_components")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(roza-appstation-bootloader-prototype)
