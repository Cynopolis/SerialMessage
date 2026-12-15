/**
 * @file test_message_parser.cpp
 * @brief Tests for the MessageParser facade: framing, parsing, and callback
 * dispatch through the public Update() -> Messageable::ParseResult API.
 *
 * The parser is composed from its layers (framing, codec, dispatcher), so
 * each test builds a fixture holding the collaborator objects and the
 * parser over them. These tests pin the parser's current documented (and,
 * where noted, quirky) behavior.
 */
#include <catch2/catch_test_macros.hpp>

#include "callbacks/callback-dispatcher.h"
#include "codecs/text-args-codec.h"
#include "framing/frame-decoder.h"
#include "loopback_byte_source.h"
#include "message-parser.h"

/**
 * @brief A fully composed parser: transport, framing, codec, dispatcher,
 * and the MessageParser over them, all stack-allocated.
 * @tparam FRAME_CAPACITY frame buffer size of the framing layer
 * @tparam MAX_ARGS argument capacity of the codec
 * @tparam MAX_CALLBACKS capacity of the dispatch table
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
struct ParserFixture
{
  /**
  * @brief The in-memory transport feeding the parser.
  */
  LoopbackByteSource source;
  /**
  * @brief The marker-delimited framing layer.
  */
  FrameDecoder<FRAME_CAPACITY> framing;
  /**
  * @brief The text argument codec.
  */
  TextArgsCodec<MAX_ARGS, FRAME_CAPACITY> codec;
  /**
  * @brief The dispatch table receiving decoded results.
  */
  CallbackDispatcher<MAX_CALLBACKS> dispatcher;
  /**
  * @brief The parser under test, composed from the layers above.
  */
  MessageParser parser{source, framing, codec, dispatcher};
};

using SmallParserFixture = ParserFixture<8, 4, 2>;    // 8-byte frame buffer
using DefaultParserFixture = ParserFixture<64, 8, 2>; // sizes match the IDF example

namespace
{
/**
* @brief Records what a dispatched callback observed.
*/
struct CallbackRecorder
{
  /**
  * @brief Number of times the handler was invoked.
  */
  int callCount{0};
  /**
  * @brief Argument count reported to the most recent invocation.
  */
  uint32_t lastCount{0};
  /**
  * @brief First arg reported to the most recent invocation.
  */
  int32_t lastFirstArg{0};

  /**
  * @brief The recorder the static handler writes to, or nullptr.
  */
  static CallbackRecorder *active;

  /**
   * @brief Callback handler that records the decoded result
   * @param result the decoded payload dispatched to the callback
   */
  static void Handler(const ArgsResult &result)
  {
    CallbackRecorder *recorder = active;
    recorder->callCount++;
    recorder->lastCount = static_cast<uint32_t>(result.size());
    recorder->lastFirstArg = result.size() > 0 ? result[0] : 0;
  }
};

CallbackRecorder *CallbackRecorder::active = nullptr;
} // namespace

TEST_CASE("Basic message parsing", "[parser]")
{
  DefaultParserFixture fixture;

  fixture.source.Feed("!128,4096,-1;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetPopulatedArgs() == 3);
  REQUIRE(fixture.parser.GetMaxArgs() == 8);
  REQUIRE(fixture.parser.GetArgs()[0] == 128);
  REQUIRE(fixture.parser.GetArgs()[1] == 4096);
  REQUIRE(fixture.parser.GetArgs()[2] == -1);
}

TEST_CASE("Bytes before the start marker are ignored", "[parser]")
{
  DefaultParserFixture fixture;

  fixture.source.Feed("garbage!42,7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(fixture.parser.GetArgs()[0] == 42);
  REQUIRE(fixture.parser.GetArgs()[1] == 7);
}

TEST_CASE("Incomplete message is not delivered until the end marker", "[parser]")
{
  DefaultParserFixture fixture;

  // No end marker yet: nothing to deliver.
  fixture.source.Feed("!7,");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::NO_DATA);

  // Feed the rest later (e.g. bytes arriving across reads); the partial
  // payload is retained and the message completes.
  fixture.source.Feed("2;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(fixture.parser.GetArgs()[0] == 7);
  REQUIRE(fixture.parser.GetArgs()[1] == 2);
}

TEST_CASE("Update with no incoming data reports NO_DATA", "[parser]")
{
  DefaultParserFixture fixture;

  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::NO_DATA);
}

TEST_CASE("Two messages in one stream are delivered on separate updates", "[parser]")
{
  DefaultParserFixture fixture;

  fixture.source.Feed("!1,2;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(fixture.parser.GetArgs()[0] == 1);

  fixture.source.Feed("!3,4;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(fixture.parser.GetArgs()[0] == 3);
  REQUIRE(fixture.parser.GetArgs()[1] == 4);
}

TEST_CASE("Empty payload reports EMPTY_PAYLOAD with zero args", "[parser]")
{
  DefaultParserFixture fixture;

  fixture.source.Feed("!;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::EMPTY_PAYLOAD);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 0);
}

// Consecutive commas collapse, so "!,,1,2;" yields two args, not three.
TEST_CASE("Consecutive commas are collapsed by strtok", "[parser]")
{
  DefaultParserFixture fixture;

  fixture.source.Feed("!,1,2;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(fixture.parser.GetArgs()[0] == 1);
  REQUIRE(fixture.parser.GetArgs()[1] == 2);
}

TEST_CASE("Payload exactly the size of the buffer is parsed intact", "[parser][buffer]")
{
  // "1234567" is exactly FRAME_CAPACITY (8) bytes including the \0 that
  // the end marker writes.
  SmallParserFixture fixture;

  fixture.source.Feed("!1234567;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetPopulatedArgs() == 1);
  REQUIRE(fixture.parser.GetArgs()[0] == 1234567);
}

// An over-long payload is dropped by the framing layer instead of being
// delivered corrupted, so the pump reports no data; a subsequent intact
// frame still parses normally.
TEST_CASE("Over-long payload is dropped without corrupting the stream", "[parser][buffer]")
{
  SmallParserFixture fixture; // 8-byte buffer

  fixture.source.Feed("!12345678901234,1;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::NO_DATA);

  fixture.source.Feed("!42;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 1);
  REQUIRE(fixture.parser.GetArgs()[0] == 42);
}

TEST_CASE("Matching callback fires with parsed args", "[callback]")
{
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  DefaultParserFixture fixture;
  fixture.parser.RegisterCallback(Callback{128, CallbackRecorder::Handler});

  fixture.source.Feed("!128,4096;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(recorder.callCount == 1);
  REQUIRE(recorder.lastCount == 2);
  REQUIRE(recorder.lastFirstArg == 128);

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Non-matching callback does not fire", "[callback]")
{
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  DefaultParserFixture fixture;
  fixture.parser.RegisterCallback(Callback{128, CallbackRecorder::Handler});

  fixture.source.Feed("!999,1;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(recorder.callCount == 0);

  CallbackRecorder::active = nullptr;
}

TEST_CASE("RegisterCallback fails when the callback table is full", "[callback]")
{
  ParserFixture<64, 8, 1> fixture; // only room for one callback

  REQUIRE(fixture.parser.RegisterCallback(Callback{1, CallbackRecorder::Handler}));
  REQUIRE_FALSE(fixture.parser.RegisterCallback(Callback{2, CallbackRecorder::Handler}));
}

TEST_CASE("Callbacks persist and fire on every matching message", "[callback]")
{
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  DefaultParserFixture fixture;
  fixture.parser.RegisterCallback(Callback{7, CallbackRecorder::Handler});

  fixture.source.Feed("!7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  fixture.source.Feed("!7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(recorder.callCount == 2);

  CallbackRecorder::active = nullptr;
}

// A frame with more args than the codec's capacity is dropped and reported.
TEST_CASE("Frame with too many args reports TOO_MANY_ARGS and is dropped", "[parser][codec]")
{
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  ParserFixture<64, 2, 2> fixture; // capacity for two args
  fixture.parser.RegisterCallback(Callback{5, CallbackRecorder::Handler});

  fixture.source.Feed("!5,1,2,3;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::TOO_MANY_ARGS); // dropped
  REQUIRE(recorder.callCount == 0);

  // A subsequent valid frame still parses and dispatches normally.
  fixture.source.Feed("!5,1;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 2);
  REQUIRE(recorder.callCount == 1);

  CallbackRecorder::active = nullptr;
}

// A single Update() drains every complete frame already buffered in the
// source, so a burst of back-to-back frames is delivered by one pump.
TEST_CASE("A single Update drains every complete frame buffered in the source", "[parser]")
{
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  ParserFixture<64, 4, 2> fixture;
  fixture.parser.RegisterCallback(Callback{1, CallbackRecorder::Handler});
  fixture.parser.RegisterCallback(Callback{3, CallbackRecorder::Handler});

  // Two complete frames are already buffered when Update() is pumped once.
  fixture.source.Feed("!1,2;!3,4;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(recorder.callCount == 2);
  REQUIRE(recorder.lastFirstArg == 3); // the second frame was the last decoded

  CallbackRecorder::active = nullptr;
}
// ---------------------------------------------------------------------------
// Message-channel routing (FrameCodec payloads dispatched by type tag)
// ---------------------------------------------------------------------------

namespace
{
/**
 * @brief A minimal message-style payload for parser-level tests.
 */
struct SampleMessage
{
  /**
   * @brief The decoded value; the first frame byte in the test codec.
   */
  int32_t value;
};

/**
 * @brief A message-style codec: the frame's first ASCII digit becomes the
 * value.
 */
class SampleMessageCodec : public FrameCodec
{
public:
  /**
   * @brief Decode a frame into the sample message
   * @param frame frame contents (without the framing markers)
   * @param length number of bytes in the frame
   * @return the DecodeStatus describing the outcome
   */
  DecodeStatus Decode(const uint8_t *frame, uint32_t length) override
  {
    if (length > MAX_FRAME_LENGTH)
    {
      return DecodeStatus::FRAME_TOO_LARGE;
    }
    if (length == 0)
    {
      return DecodeStatus::PARSE_ERROR;
    }
    message.value = static_cast<int32_t>(frame[0] - '0');
    return DecodeStatus::OK;
  }

  /**
   * @brief Message routing uses type tags, not IDs
   * @return 0
   */
  int32_t MessageId() const override { return 0; }

  /**
   * @brief Identify the decoded message type
   * @return the SampleMessage type tag
   */
  const void *MessageType() const override { return MessageTypeTag<SampleMessage>::Value(); }

  /**
   * @brief Access the decoded message, type-erased
   * @return a pointer to the sample message
   */
  const void *Message() const override { return &message; }

private:
  /**
  * @brief Largest frame this codec accepts.
  */
  static constexpr uint32_t MAX_FRAME_LENGTH{4};
  /**
  * @brief The message decoded by the most recent successful Decode().
  */
  SampleMessage message{};
};
} // namespace

/**
 * @brief A message-pipeline parser: text framing over a message-style codec.
 */
struct MessageParserFixture
{
  /**
  * @brief The in-memory transport feeding the parser.
  */
  LoopbackByteSource source;
  /**
  * @brief The marker-delimited framing layer.
  */
  FrameDecoder<16> framing;
  /**
  * @brief The message-style sample codec.
  */
  SampleMessageCodec codec;
  /**
  * @brief The dispatch table receiving decoded results.
  */
  CallbackDispatcher<1, 2> dispatcher;
  /**
  * @brief The parser under test, composed from the layers above.
  */
  MessageParser parser{source, framing, codec, dispatcher};
};

TEST_CASE("Message frames route to typed handlers", "[parser][message]")
{
  MessageParserFixture fixture;
  SampleMessage received{};
  bool called = false;

  REQUIRE(fixture.parser.RegisterMessageCallback(MakeMessageCallback<SampleMessage>(
      0, [&received, &called](const SampleMessage &message) {
        received = message;
        called = true;
      })));

  fixture.source.Feed("!7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(called);
  REQUIRE(received.value == 7);
}

TEST_CASE("An undecodable frame reports PARSE_ERROR", "[parser][message]")
{
  MessageParserFixture fixture;
  bool called = false;

  REQUIRE(fixture.parser.RegisterMessageCallback(MakeMessageCallback<SampleMessage>(
      0, [&called](const SampleMessage &) { called = true; })));

  // An empty frame is a decode failure for message-style codecs.
  fixture.source.Feed("!;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::PARSE_ERROR);
  REQUIRE_FALSE(called);
}

TEST_CASE("An oversized frame reports FRAME_TOO_LARGE", "[parser][message]")
{
  MessageParserFixture fixture;
  bool called = false;

  REQUIRE(fixture.parser.RegisterMessageCallback(MakeMessageCallback<SampleMessage>(
      0, [&called](const SampleMessage &) { called = true; })));

  // The framing accepts the frame (capacity 16) but the codec's limit is 4.
  fixture.source.Feed("!12345;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::FRAME_TOO_LARGE);
  REQUIRE_FALSE(called);
}

TEST_CASE("The args accessors report empty on a message pipeline", "[parser][message]")
{
  MessageParserFixture fixture;

  fixture.source.Feed("!7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(fixture.parser.GetArgs().empty());
  REQUIRE(fixture.parser.GetMaxArgs() == 0);
  REQUIRE(fixture.parser.GetPopulatedArgs() == 0);
}

TEST_CASE("A message pipeline ignores argument callbacks", "[parser][message]")
{
  MessageParserFixture fixture;
  int argumentCalls = 0;

  // The dispatcher's argument table can hold registrations, but a
  // message-style codec never routes through it.
  REQUIRE(fixture.parser.RegisterCallback(Callback{
      7, [&argumentCalls](const ArgsResult &) { argumentCalls++; }}));

  fixture.source.Feed("!7;");
  REQUIRE(fixture.parser.Update() == Messageable::ParseResult::OK);
  REQUIRE(argumentCalls == 0);
}
