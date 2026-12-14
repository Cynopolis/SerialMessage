cmake_minimum_required(VERSION 3.16)

# Development project for building the SerialMessage library as an ESP-IDF
# component. Point it at the repository root with EXTRA_COMPONENT_DIRS and
# build like any IDF project:
#
#   source $IDF_PATH/export.sh
#   idf.py set-target esp32
#   idf.py build
#
# To also compile the Arduino-based hardware drivers, run
#   idf.py -DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON build
# after adding espressif/arduino-esp32 (and an esp-telnet component) to this
# project's main/idf_component.yml.

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(serial_message_dev)