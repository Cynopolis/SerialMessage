# Message Interface
add_library(telnet-byte-source-intf
    INTERFACE
)

target_include_directories(telnet-byte-source-intf
    INTERFACE
    .
)

target_link_libraries(telnet-byte-source-intf
    INTERFACE
)

# telnet-byte-source
add_library(telnet-byte-source 
    STATIC
    telnet-byte-source.cpp
)

target_link_libraries(telnet-byte-source 
    PUBLIC
    message-intf
    PRIVATE
    arduino-fake-intf
)

set_target_properties(telnet-byte-source
    PROPERTIES
    LINKER_LANGUAGE CXX
)