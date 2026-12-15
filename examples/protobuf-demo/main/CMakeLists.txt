idf_component_register(SRCS "main.cpp" INCLUDE_DIRS "."
                       PRIV_INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../messages")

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
target_include_directories(${COMPONENT_LIB} SYSTEM PRIVATE
    ${embeddedproto-src_SOURCE_DIR}/src
)

# messages/reading.h (shared with examples/desktop-demo) is generated from
# messages/reading.proto with the Embedded Proto protoc plugin and committed,
# so the demo builds without a protobuf toolchain. To regenerate after
# editing the proto (protoc 27.x, Embedded Proto 4.0):
#
#   protoc -I examples/messages \
#     --plugin=protoc-gen-eams=<path-to>/protoc-gen-eams \
#     --eams_out=examples/messages examples/messages/reading.proto