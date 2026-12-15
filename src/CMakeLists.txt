# NOTE: ESP-IDF builds are handled by the repository-root CMakeLists.txt,
# which calls idf_component_register() directly (the component manifest is
# idf_component.yml in the repository root). This file only defines the
# desktop / standalone targets.

include(GNUInstallDirs)

# -------------------------
# Message interface
# -------------------------
add_library(message-intf INTERFACE)

target_include_directories(message-intf
    INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# The core headers use std::span (C++20).
target_compile_features(message-intf INTERFACE cxx_std_20)

# -------------------------
# message-parser (facade implementation TU)
# -------------------------
add_library(message-parser STATIC message-parser.cpp)

target_link_libraries(message-parser
    PUBLIC
    message-intf
)

target_compile_features(message-parser PUBLIC cxx_std_20)

set_target_properties(message-parser
    PROPERTIES
    LINKER_LANGUAGE CXX
)

# -------------------------
# Hardware drivers (Arduino only)
# -------------------------
if(SERIALMESSAGE_BUILD_HARDWARE_DRIVERS)
    if(NOT TARGET arduino-fake-intf)
        message(FATAL_ERROR
            "SERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON requires the "
            "arduino-fake-intf target (the fake Arduino headers in "
            "unit-test/arduino-fake). Configure this library through the "
            "top-level CMakeLists.txt, or provide your own arduino-fake-intf "
            "target before adding this directory.")
    endif()

    add_subdirectory(hardware-drivers)
endif()