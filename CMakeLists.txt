# components/SerialMessage/CMakeLists.txt

if(COMMAND idf_component_register)

    # Core parser only, by default: the glob must skip src/hardware-drivers,
    # which needs the Arduino core. The unit-test fake Arduino headers must
    # never enter an IDF build's include path either (they would shadow the
    # real arduino-esp32 headers).
    file(GLOB_RECURSE SRCS "src/*.cpp")
    list(FILTER SRCS EXCLUDE REGEX ".*/hardware-drivers/.*")

    # The Arduino-based hardware drivers opt in via
    # -DSERIALMESSAGE_BUILD_HARDWARE_DRIVERS=ON, matching the README and
    # idf_component.yml: they are only compiled when the application project
    # provides the Arduino core.
    set(DRIVER_INCLUDE_DIRS "")
    if(SERIALMESSAGE_BUILD_HARDWARE_DRIVERS)
        file(GLOB_RECURSE DRIVER_SRCS "src/hardware-drivers/*.cpp")
        list(APPEND SRCS ${DRIVER_SRCS})

        file(GLOB DRIVER_DIRS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} "src/hardware-drivers/*")
        list(APPEND DRIVER_INCLUDE_DIRS "src/hardware-drivers")
        foreach(DIR ${DRIVER_DIRS})
            if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${DIR}")
                list(APPEND DRIVER_INCLUDE_DIRS "${DIR}")
            endif()
        endforeach()
    endif()

    # Register component
    idf_component_register(
        SRCS ${SRCS}
        INCLUDE_DIRS
            src
            ${DRIVER_INCLUDE_DIRS}
    )

    # The core headers use std::span (C++20).
    target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_20)

else()

    # =========================
    # DESKTOP BUILD
    # =========================

    # CMP0048 (project VERSION) needs a minimum version; 3.16 matches the
    # bundled ESP-IDF dev project.
    cmake_minimum_required(VERSION 3.16)

    # Always emit build/compile_commands.json for clangd/tooling; the repo
    # root symlink (see .gitignore) points editors at it.
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    # Single source of truth is the VERSION file at the repository root;
    # scripts/sync_version.py (run by the version-sync workflow) keeps the
    # manifests in sync. SameMajorVersion compatibility below mirrors the
    # hard-break-per-major policy this library follows.
    project(SerialMessage VERSION 2.1.0 LANGUAGES CXX)

    # Fake Arduino headers reused by the hardware-driver builds
    add_subdirectory(unit-test/arduino-fake)

    add_subdirectory(src/hardware-drivers)

    # Message Interface
    include(GNUInstallDirs)
    add_library(message-intf INTERFACE)
    target_include_directories(message-intf INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
    # The core headers use std::span (C++20).
    target_compile_features(message-intf INTERFACE cxx_std_20)

    # Message implementation
    add_library(message-parser STATIC src/message-parser.cpp)
    target_link_libraries(message-parser PUBLIC message-intf)
    target_compile_features(message-parser PUBLIC cxx_std_20)
    set_target_properties(message-parser PROPERTIES LINKER_LANGUAGE CXX)

    # The Embedded Proto payload codec is optional: it drags in the
    # Embedded Proto library, which consumers add themselves in ESP-IDF
    # builds. Desktop builds fetch it for the tests when enabled.
    option(SERIALMESSAGE_BUILD_PROTOBUF_CODEC
           "Build the Embedded Proto payload codec and its tests" OFF)

    # Unit tests
    if(SERIALMESSAGE_BUILD_TESTS)
        enable_testing()
        add_subdirectory(unit-test)
    endif()

    # -------------------------
    # Install / package config
    # -------------------------
    # Only the core parser is exported; the hardware drivers need an
    # Arduino toolchain (see the README).
    include(CMakePackageConfigHelpers)

    install(TARGETS message-intf message-parser
        EXPORT SerialMessageTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    # The core headers install into include/ mirroring the src/ layout
    # ("framing/framing.h" etc.). Listed explicitly: src/ also contains the
    # Arduino-only drivers.
    install(FILES
        src/byte-source.h
        src/message-parser.h
        src/messageable.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    install(FILES
        src/framing/framing.h
        src/framing/frame-decoder.h
        src/framing/length-prefix-frame-decoder.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/framing
    )
    install(FILES
        src/codecs/frame-codec.h
        src/codecs/payload-codec.h
        src/codecs/csv-codec.h
        src/codecs/message-type-tag.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/codecs
    )
    if(SERIALMESSAGE_BUILD_PROTOBUF_CODEC)
        install(FILES
            src/codecs/protobuf-codec.h
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/codecs
        )
    endif()
    install(FILES
        src/callbacks/message-callback.h
        src/callbacks/dispatcher.h
        src/callbacks/sized-callback-dispatcher.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/callbacks
    )

    install(EXPORT SerialMessageTargets
        FILE SerialMessageTargets.cmake
        NAMESPACE SerialMessage::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SerialMessage
    )

    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/SerialMessageConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/SerialMessageConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SerialMessage
    )

    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/SerialMessageConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )

    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/SerialMessageConfig.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/SerialMessageConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/SerialMessage
    )

endif()
