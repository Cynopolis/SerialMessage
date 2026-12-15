option(SERIALMESSAGE_BUILD_TESTS "Build the SerialMessage unit tests (requires network on first configure)" OFF)

if(SERIALMESSAGE_BUILD_TESTS)
    include(FetchContent)

    # Catch2 (single-header-style usage; v3 requires C++14, tests are built
    # with C++20 to match the library's std::span requirement)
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
        test_length_prefix_framing.cpp
        test_message_channel.cpp
        test_message_parser.cpp
        test_messageable.cpp
        test_text_args_codec.cpp
    )

    target_compile_features(serialmessage-tests PRIVATE cxx_std_20)
    target_include_directories(serialmessage-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    target_link_libraries(serialmessage-tests PRIVATE Catch2::Catch2WithMain message-parser)

    include(CTest)
    include(Catch)
    catch_discover_tests(serialmessage-tests)
endif()