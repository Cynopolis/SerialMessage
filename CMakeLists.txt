# components/SerialMessage/CMakeLists.txt

if(COMMAND idf_component_register)

    # Grab all cpp sources in src (ignore unit-test)
    file(GLOB_RECURSE SRCS "src/*.cpp")

    # Only include driver folders
    file(GLOB DRIVER_DIRS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} "src/hardware-drivers/*")
    set(DRIVER_INCLUDE_DIRS "")
    foreach(DIR ${DRIVER_DIRS})
        if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${DIR}")
            list(APPEND DRIVER_INCLUDE_DIRS "${DIR}")
        endif()
    endforeach()

    # Explicitly add Arduino fake headers for unit testing
    set(ARDUINO_FAKE_DIR "unit-test/arduino-fake")

    # Register component
    idf_component_register(
        SRCS ${SRCS}
        INCLUDE_DIRS
            src
            src/hardware-drivers
            ${DRIVER_INCLUDE_DIRS}
            ${ARDUINO_FAKE_DIR}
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
