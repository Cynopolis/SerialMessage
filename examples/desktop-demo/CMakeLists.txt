cmake_minimum_required(VERSION 3.16)

# Desktop demos for the SerialMessage core parser: the library is pure C++
# and needs no hardware, so both demos run directly on the development PC.
#
#   cmake -S examples/desktop-demo -B build/desktop-demo
#   cmake --build build/desktop-demo
#   ./build/desktop-demo/csv_demo        # interactive: type "!128,4096,1;"
#   ./build/desktop-demo/protobuf_demo   # self-contained: encode, frame, decode
#
# csv_demo reads stdin as its byte stream; protobuf_demo feeds a
# length-prefixed, serialized message through a loopback source.

project(serial_message_desktop_demos LANGUAGES CXX)

# The protobuf demo always needs Embedded Proto here, so opt in regardless
# of the library default.
set(SERIALMESSAGE_BUILD_PROTOBUF_CODEC ON CACHE BOOL "" FORCE)

# The library under demo; its desktop branch defines the message-parser and
# message-intf targets.
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../.. serialmessage)

add_executable(csv_demo csv_demo.cpp)
target_link_libraries(csv_demo PRIVATE message-parser)

# Embedded Proto supplies the message runtime ProtobufCodec includes. Only
# the headers are needed, so populate the source without building the
# library's own tests; the first configure needs network access.
include(FetchContent)
FetchContent_Declare(
    embeddedproto-src
    GIT_REPOSITORY https://github.com/Embedded-AMS/EmbeddedProto.git
    GIT_TAG 4.0.0
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(embeddedproto-src)
if(NOT embeddedproto-src_POPULATED)
    FetchContent_Populate(embeddedproto-src)
endif()
add_library(embedded-proto-intf INTERFACE)
target_include_directories(embedded-proto-intf SYSTEM INTERFACE
    ${embeddedproto-src_SOURCE_DIR}/src
)

# The generated message is shared with examples/protobuf-demo (see
# examples/messages/reading.proto for the regeneration command).
add_executable(protobuf_demo protobuf_demo.cpp)
target_link_libraries(protobuf_demo PRIVATE message-parser embedded-proto-intf)
target_include_directories(protobuf_demo PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../messages
)