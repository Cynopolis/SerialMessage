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
    set(SERIALMESSAGE_TEST_SOURCES
        test_callback_dispatcher.cpp
        test_frame_decoder.cpp
        test_length_prefix_framing.cpp
        test_message_channel.cpp
        test_message_parser.cpp
        test_messageable.cpp
        test_text_args_codec.cpp
    )

    add_executable(serialmessage-tests ${SERIALMESSAGE_TEST_SOURCES})

    target_compile_features(serialmessage-tests PRIVATE cxx_std_20)
    target_include_directories(serialmessage-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../src)
    target_link_libraries(serialmessage-tests PRIVATE Catch2::Catch2WithMain message-parser)

    if(SERIALMESSAGE_BUILD_PROTOBUF_CODEC)
        # Embedded Proto supplies the message runtime the codec includes;
        # its headers live under <repo>/src and are used as
        # <EmbeddedProto/...>.
        # Populate only: the library's own CMakeLists builds its test suite,
        # which this project does not want; the headers are all that is
        # needed.
        FetchContent_Declare(
            embeddedproto-src
            GIT_REPOSITORY https://github.com/Embedded-AMS/EmbeddedProto.git
            GIT_TAG 4.0.0
            GIT_SHALLOW TRUE
        )
        FetchContent_GetProperties(embeddedproto-src)
        if(NOT embeddedproto-src_POPULATED)
            FetchContent_Populate(embeddedproto-src)
        endif()
        add_library(embedded-proto-intf INTERFACE)
        target_include_directories(embedded-proto-intf SYSTEM INTERFACE
            ${embeddedproto-src_SOURCE_DIR}/src
        )

        target_sources(serialmessage-tests PRIVATE test_protobuf_codec.cpp)
        target_include_directories(serialmessage-tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/test-messages
        )
        target_link_libraries(serialmessage-tests PRIVATE embedded-proto-intf)
    endif()

    include(CTest)
    include(Catch)
    catch_discover_tests(serialmessage-tests)
endif()