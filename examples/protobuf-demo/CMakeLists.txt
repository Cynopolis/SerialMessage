cmake_minimum_required(VERSION 3.16)

# Demo project for the SerialMessage binary payload path: length-prefixed
# framing, ProtobufCodec, and type-tagged dispatch. Point it at the
# repository root with EXTRA_COMPONENT_DIRS and build like any IDF project:
#
#   source $IDF_PATH/export.sh
#   idf.py set-target esp32
#   idf.py build
#
# The first configure fetches the Embedded Proto headers via FetchContent,
# so it needs network access once.

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(serial_message_protobuf_demo)