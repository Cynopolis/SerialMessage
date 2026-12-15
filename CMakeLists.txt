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
    # provides the Arduino core (and esp-telnet for the telnet driver).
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

else()

    # =========================
    # DESKTOP BUILD
    # =========================

    # CMP0048 (project VERSION) needs a minimum version; 3.16 matches the
    # bundled ESP-IDF dev project.
    cmake_minimum_required(VERSION 3.16)

    # Single source of truth is the VERSION file at the repository root;
    # scripts/sync_version.py (run by the version-sync workflow) keeps the
    # manifests in sync. SameMajorVersion compatibility below mirrors the
    # hard-break-per-major policy this library follows.
    project(SerialMessage VERSION 2.0.0 LANGUAGES CXX)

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

    # Message implementation
    add_library(message-parser STATIC src/message-parser.cpp)
    target_link_libraries(message-parser PUBLIC message-intf)
    set_target_properties(message-parser PROPERTIES LINKER_LANGUAGE CXX)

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

    # The library's includes are flat ("message-parser.h" etc.), so the
    # core headers install flat, matching message-intf's INSTALL_INTERFACE.
    # Listed explicitly: src/ also contains the Arduino-only drivers.
    # message-parser.cpp ships too because message-parser.h #includes it
    # (the template implementation TU pattern); consumers need it at
    # include time.
    install(FILES
        src/byte-source.h
        src/callback-dispatcher.h
        src/frame-decoder.h
        src/message-callback.h
        src/message-parser.h
        src/message-parser.cpp
        src/messageable.h
        src/text-args-codec.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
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
