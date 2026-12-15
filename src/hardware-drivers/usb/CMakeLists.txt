# Message Interface
add_library(usb-byte-source-intf
    INTERFACE
)

target_include_directories(usb-byte-source-intf
    INTERFACE
    .
)

target_link_libraries(usb-byte-source-intf
    INTERFACE
)

# usb-byte-source
add_library(usb-byte-source 
    STATIC
    usb-byte-source.cpp
)

target_link_libraries(usb-byte-source 
    PUBLIC
    message-intf
    PRIVATE
    arduino-fake-intf
)

set_target_properties(usb-byte-source
    PROPERTIES
    LINKER_LANGUAGE CXX
)