/**
 * @file test_message_parser.cpp
 * @brief Tests for the MessageParser facade: framing, parsing, and callback
 * dispatch through the public Update() -> ParseResult API.
 *
 * These tests pin the parser's current documented (and, where noted, quirky)
 * behavior. Flag-based consumption (IsNewData/ClearNewData) was retired in
 * phase 5: Update()'s return value is now the consumption signal.
 */
#include <catch2/catch_test_macros.hpp>

#include "loopback_byte_source.h"
#include "message-parser.h"

using SmallParser = MessageParser<8, 4, 2>;    // 8-byte frame buffer
using DefaultParser = MessageParser<64, 8, 2>; // sizes match the IDF example

TEST_CASE("Basic message parsing", "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  source.Feed("!128,4096,-1;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(parser.GetPopulatedArgs() == 3);
  REQUIRE(parser.GetMaxArgs() == 8);
  REQUIRE(parser.GetArgs()[0] == 128);
  REQUIRE(parser.GetArgs()[1] == 4096);
  REQUIRE(parser.GetArgs()[2] == -1);
}

TEST_CASE("Bytes before the start marker are ignored", "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  source.Feed("garbage!42,7;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(parser.GetArgs()[0] == 42);
  REQUIRE(parser.GetArgs()[1] == 7);
}

TEST_CASE("Incomplete message is not delivered until the end marker",
          "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  // No end marker yet: nothing to deliver.
  source.Feed("!7,");
  REQUIRE(parser.Update() == ParseResult::NO_DATA);

  // Feed the rest later (e.g. bytes arriving across reads); the partial
  // payload is retained and the message completes.
  source.Feed("2;");
  REQUIRE(parser.Update() == ParseResult::OK);
  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(parser.GetArgs()[0] == 7);
  REQUIRE(parser.GetArgs()[1] == 2);
}

TEST_CASE("Update with no incoming data reports NO_DATA", "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  REQUIRE(parser.Update() == ParseResult::NO_DATA);
}

TEST_CASE("Two messages in one stream are delivered on separate updates",
          "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  source.Feed("!1,2;");
  REQUIRE(parser.Update() == ParseResult::OK);
  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(parser.GetArgs()[0] == 1);

  source.Feed("!3,4;");
  REQUIRE(parser.Update() == ParseResult::OK);
  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(parser.GetArgs()[0] == 3);
  REQUIRE(parser.GetArgs()[1] == 4);
}

TEST_CASE("Empty payload reports EMPTY_PAYLOAD with zero args", "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  source.Feed("!;");
  REQUIRE(parser.Update() == ParseResult::EMPTY_PAYLOAD);
  REQUIRE(parser.GetPopulatedArgs() == 0);
}

// Historic strtok() behavior, pinned by design: consecutive commas collapse,
// so "!,,1,2;" yields two args, not three.
TEST_CASE("Consecutive commas are collapsed by strtok", "[parser]") {
  LoopbackByteSource source;
  DefaultParser parser(source);

  source.Feed("!,1,2;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(parser.GetArgs()[0] == 1);
  REQUIRE(parser.GetArgs()[1] == 2);
}

TEST_CASE("Payload exactly the size of the buffer is parsed intact",
          "[parser][buffer]") {
  // "1234567" is exactly FRAME_CAPACITY (8) bytes including the \0 that
  // the end marker writes.
  LoopbackByteSource source;
  SmallParser parser(source);

  source.Feed("!1234567;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(parser.GetPopulatedArgs() == 1);
  REQUIRE(parser.GetArgs()[0] == 1234567);
}

// Known quirk: an over-long payload does NOT overflow the buffer (the index
// is clamped at FRAME_CAPACITY - 1), but the received characters are
// silently corrupted by repeated overwrites of the last slot. The message
// still terminates. The refactor plan keeps this until it is deliberately
// fixed; this test pins the "it terminates and stays in bounds" contract.
TEST_CASE("Over-long payload still terminates without overrun",
          "[parser][buffer]") {
  LoopbackByteSource source;
  SmallParser parser(source); // 8-byte buffer

  source.Feed("!12345678901234,1;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(parser.GetPopulatedArgs() >= 1);
}

namespace {
/** @brief Records what a dispatched callback observed. */
struct CallbackRecorder {
  /** @brief Number of times the handler was invoked. */
  int callCount{0};
  /** @brief Argument count reported to the most recent invocation. */
  uint32_t lastCount{0};
  /** @brief First arg reported to the most recent invocation. */
  int32_t lastFirstArg{0};

  /** @brief The recorder the static handler writes to, or nullptr. */
  static CallbackRecorder *active;

  /**
   * @brief Callback handler that records the decoded result
   * @param result the decoded payload dispatched to the callback
   */
  static void Handler(const ArgsResult &result) {
    CallbackRecorder *recorder = active;
    recorder->callCount++;
    recorder->lastCount = result.count;
    recorder->lastFirstArg = result.count > 0 ? result.args[0] : 0;
  }
};
CallbackRecorder *CallbackRecorder::active = nullptr;
} // namespace

TEST_CASE("Matching callback fires with parsed args", "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  LoopbackByteSource source;
  DefaultParser parser(source);
  REQUIRE(parser.RegisterCallback(
      callback_intf::Callback{128, CallbackRecorder::Handler}));

  source.Feed("!128,4096;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(recorder.callCount == 1);
  REQUIRE(recorder.lastCount == 2);
  REQUIRE(recorder.lastFirstArg == 128);

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Non-matching callback does not fire", "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  LoopbackByteSource source;
  DefaultParser parser(source);
  parser.RegisterCallback(
      callback_intf::Callback{128, CallbackRecorder::Handler});

  source.Feed("!999,1;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(recorder.callCount == 0);

  CallbackRecorder::active = nullptr;
}

TEST_CASE("RegisterCallback fails when the callback table is full",
          "[callback]") {
  LoopbackByteSource source;
  MessageParser<64, 8, 1> parser(source); // only room for one callback

  REQUIRE(parser.RegisterCallback(
      callback_intf::Callback{1, CallbackRecorder::Handler}));
  REQUIRE_FALSE(parser.RegisterCallback(
      callback_intf::Callback{2, CallbackRecorder::Handler}));
}

TEST_CASE("Callbacks persist and fire on every matching message",
          "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  LoopbackByteSource source;
  DefaultParser parser(source);
  parser.RegisterCallback(
      callback_intf::Callback{7, CallbackRecorder::Handler});

  source.Feed("!7;");
  REQUIRE(parser.Update() == ParseResult::OK);

  source.Feed("!7;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(recorder.callCount == 2);

  CallbackRecorder::active = nullptr;
}

// Phase-2 overflow fix, now surfaced through the API: a frame with more args
// than MAX_ARGS is dropped and reported, instead of the original
// out-of-bounds write.
TEST_CASE("Frame with too many args reports TOO_MANY_ARGS and is dropped",
          "[parser][codec]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  LoopbackByteSource source;
  MessageParser<64, 2, 2> parser(source); // capacity for two args
  parser.RegisterCallback(
      callback_intf::Callback{5, CallbackRecorder::Handler});

  source.Feed("!5,1,2,3;");
  REQUIRE(parser.Update() == ParseResult::TOO_MANY_ARGS); // dropped
  REQUIRE(recorder.callCount == 0);

  // A subsequent valid frame still parses and dispatches normally.
  source.Feed("!5,1;");
  REQUIRE(parser.Update() == ParseResult::OK);
  REQUIRE(parser.GetPopulatedArgs() == 2);
  REQUIRE(recorder.callCount == 1);

  CallbackRecorder::active = nullptr;
}
// Review issue (deliberately left unfixed): Update() currently delivers at
// most one frame per pump, so a burst of back-to-back frames needs one
// Update() call each. The intended contract is that a single Update() drains
// every complete frame already buffered in the source. This test fails until
// the pump drains the source.
TEST_CASE("A single Update drains every complete frame buffered in the source",
          "[parser]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  LoopbackByteSource source;
  MessageParser<64, 4, 2> parser(source);
  parser.RegisterCallback(callback_intf::Callback{1, CallbackRecorder::Handler});
  parser.RegisterCallback(callback_intf::Callback{3, CallbackRecorder::Handler});

  // Two complete frames are already buffered when Update() is pumped once.
  source.Feed("!1,2;!3,4;");
  REQUIRE(parser.Update() == ParseResult::OK);

  REQUIRE(recorder.callCount == 2);
  REQUIRE(recorder.lastFirstArg == 3); // the second frame was the last decoded

  CallbackRecorder::active = nullptr;
}
