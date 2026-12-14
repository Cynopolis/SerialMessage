# Message Interface
add_library(bluetooth-byte-source-intf
    INTERFACE
)

target_include_directories(bluetooth-byte-source-intf
    INTERFACE
    .
)

target_link_libraries(bluetooth-byte-source-intf
    INTERFACE
)

# serial-message
add_library(bluetooth-byte-source 
    STATIC
    bluetooth-byte-source.cpp
)

target_link_libraries(bluetooth-byte-source 
    PUBLIC
    bluetooth-byte-source-intf
    message-intf
    PRIVATE
    arduino-fake-intf
)

set_target_properties(bluetooth-byte-source
    PROPERTIES
    LINKER_LANGUAGE CXX
)