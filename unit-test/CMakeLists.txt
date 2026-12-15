option(SERIALMESSAGE_BUILD_TESTS "Build the SerialMessage unit tests (requires network on first configure)" OFF)

if(SERIALMESSAGE_BUILD_TESTS)
    include(FetchContent)

    # Catch2 (single-header-style usage; v3 requires C++14, tests are built
    # with C++17 even though the library itself stays C++11-compatible)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)

    # Core parser + Messageable tests
    add_executable(serialmessage-tests
        test_callback_dispatcher.cpp
        test_frame_decoder.cpp
        test_message_parser.cpp
        test_messageable.cpp
        test_text_args_codec.cpp
        test_telnet_byte_source.cpp
    )

    target_compile_features(serialmessage-tests PRIVATE cxx_std_17)
    target_include_directories(serialmessage-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
        ${CMAKE_CURRENT_SOURCE_DIR}/../src/hardware-drivers/telnet
        ${CMAKE_CURRENT_SOURCE_DIR}/arduino-fake
    )
    target_link_libraries(serialmessage-tests PRIVATE Catch2::Catch2WithMain)

    include(CTest)
    include(Catch)
    catch_discover_tests(serialmessage-tests)
endif()