# Message Interface
add_library(serial-byte-source-intf
    INTERFACE
)

target_include_directories(serial-byte-source-intf
    INTERFACE
    .
)

target_link_libraries(serial-byte-source-intf
    INTERFACE
)

# serial-byte-source
add_library(serial-byte-source 
    STATIC
    serial-byte-source.cpp
)

target_link_libraries(serial-byte-source 
    PUBLIC
    message-intf
    PRIVATE
    arduino-fake-intf
)

set_target_properties(serial-byte-source
    PROPERTIES
    LINKER_LANGUAGE CXX
)