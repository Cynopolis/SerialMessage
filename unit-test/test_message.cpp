/**
 * @file test_message.cpp
 * @brief Regression tests for the core Message<...> parser: framing state
 * machine, argument parsing, and callback dispatch.
 *
 * These tests pin down the CURRENT documented (and, where noted, quirky)
 * behavior of the parser so the upcoming layer-separation refactor cannot
 * silently change semantics.
 */
#include <catch2/catch_test_macros.hpp>

#include "loopback_message.h"

using SmallMessage = LoopbackMessage<8, 4, 2>;   // 8-byte serial buffer
using DefaultMessage = LoopbackMessage<64, 8, 2>; // same sizes as the IDF example

TEST_CASE("Basic message parsing", "[parser]") {
  DefaultMessage message;
  message.Init(115200);

  message.Feed("!128,4096,-1;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 3);
  REQUIRE(message.GetMaxArgs() == 8);
  REQUIRE(message.GetArgs()[0] == 128);
  REQUIRE(message.GetArgs()[1] == 4096);
  REQUIRE(message.GetArgs()[2] == -1);
}

TEST_CASE("Bytes before the start marker are ignored", "[parser]") {
  DefaultMessage message;

  message.Feed("garbage!42,7;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(message.GetArgs()[0] == 42);
  REQUIRE(message.GetArgs()[1] == 7);
}

TEST_CASE("Incomplete message is not delivered until the end marker",
          "[parser]") {
  DefaultMessage message;

  // No end marker yet: nothing to deliver.
  message.Feed("!7,");
  message.Update();
  REQUIRE_FALSE(message.IsNewData());

  // Feed the rest later (e.g. bytes arriving across reads); the partial
  // payload is retained and the message completes.
  message.Feed("2;");
  message.Update();
  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(message.GetArgs()[0] == 7);
  REQUIRE(message.GetArgs()[1] == 2);
}

TEST_CASE("Update with no incoming data is a no-op", "[parser]") {
  DefaultMessage message;

  message.Update();
  REQUIRE_FALSE(message.IsNewData());
}

TEST_CASE("Two messages in one stream are delivered on separate updates",
          "[parser]") {
  DefaultMessage message;

  message.Feed("!1,2;");
  message.Update();
  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(message.GetArgs()[0] == 1);

  message.ClearNewData();
  REQUIRE_FALSE(message.IsNewData());

  message.Feed("!3,4;");
  message.Update();
  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(message.GetArgs()[0] == 3);
  REQUIRE(message.GetArgs()[1] == 4);
}

TEST_CASE("ClearNewData clears the flag", "[parser]") {
  DefaultMessage message;

  message.Feed("!5;");
  message.Update();
  REQUIRE(message.IsNewData());

  message.ClearNewData();
  REQUIRE_FALSE(message.IsNewData());
}

TEST_CASE("Empty payload delivers zero args", "[parser]") {
  DefaultMessage message;

  message.Feed("!;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 0);
}

// NOTE: strtok() collapses consecutive commas, so "!,1,2;" yields two args,
// not three. This is existing behavior the refactor must preserve (or
// deliberately change).
TEST_CASE("Consecutive commas are collapsed by strtok", "[parser]") {
  DefaultMessage message;

  message.Feed("!,1,2;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(message.GetArgs()[0] == 1);
  REQUIRE(message.GetArgs()[1] == 2);
}

TEST_CASE("Payload exactly the size of the buffer is parsed intact",
          "[parser][buffer]") {
  // "1234567" is exactly SERIAL_BUFFER_SIZE (8) bytes including the \0 that
  // the end marker writes.
  SmallMessage message;

  message.Feed("!1234567;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 1);
  REQUIRE(message.GetArgs()[0] == 1234567);
}

// Known quirk: an over-long payload does NOT overflow the buffer (the index
// is clamped at SERIAL_BUFFER_SIZE - 1), but the received characters are
// silently corrupted by repeated overwrites of the last slot. The message
// still terminates. The refactor should fix the corruption; this test only
// pins the "it terminates and stays in bounds" contract.
TEST_CASE("Over-long payload still terminates without overrun",
          "[parser][buffer]") {
  SmallMessage message; // 8-byte buffer

  message.Feed("!12345678901234,1;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() >= 1);
}

namespace {
/** @brief Records what a dispatched callback observed. */
struct CallbackRecorder {
  /** @brief Number of times the handler was invoked. */
  int callCount{0};
  /** @brief Length reported to the most recent invocation. */
  uint32_t lastLength{0};
  /** @brief First arg reported to the most recent invocation. */
  int32_t lastFirstArg{0};
  /** @brief What the handler returns (drives the auto-clear contract). */
  bool returnValues;

  /** @brief The recorder the static handler writes to, or nullptr. */
  static CallbackRecorder *active;

  /**
   * @brief Callback handler that records its arguments
   * @param data the parsed arguments dispatched to the callback
   * @param length the number of parsed arguments
   * @return the configured return value (true = consumer is done)
   */
  static bool Handler(const uint32_t *data, uint32_t length) {
    CallbackRecorder *recorder = active;
    recorder->callCount++;
    recorder->lastLength = length;
    recorder->lastFirstArg = static_cast<int32_t>(data[0]);
    return recorder->returnValues;
  }
};
CallbackRecorder *CallbackRecorder::active = nullptr;
} // namespace

TEST_CASE("Matching callback fires with parsed args", "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;
  recorder.returnValues = false; // consumer clears manually

  DefaultMessage message;
  REQUIRE(message.RegisterCallback(callback_intf::Callback{128, CallbackRecorder::Handler}));

  message.Feed("!128,4096;");
  message.Update();

  REQUIRE(recorder.callCount == 1);
  REQUIRE(recorder.lastLength == 2);
  REQUIRE(recorder.lastFirstArg == 128);
  // Handler returned false: the consumer must clear the flag itself.
  REQUIRE(message.IsNewData());

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Non-matching callback does not fire", "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;

  DefaultMessage message;
  message.RegisterCallback(callback_intf::Callback{128, CallbackRecorder::Handler});

  message.Feed("!999,1;");
  message.Update();

  REQUIRE(recorder.callCount == 0);
  REQUIRE(message.IsNewData()); // untouched, consumer clears manually

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Callback returning true auto-clears the new-data flag",
          "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;
  recorder.returnValues = true;

  DefaultMessage message;
  message.RegisterCallback(callback_intf::Callback{1, CallbackRecorder::Handler});

  message.Feed("!1,2;");
  message.Update();

  REQUIRE(recorder.callCount == 1);
  REQUIRE_FALSE(message.IsNewData());

  CallbackRecorder::active = nullptr;
}

TEST_CASE("RegisterCallback fails when the callback table is full",
          "[callback]") {
  LoopbackMessage<64, 8, 1> message; // only room for one callback

  REQUIRE(message.RegisterCallback(
      callback_intf::Callback{1, CallbackRecorder::Handler}));
  REQUIRE_FALSE(message.RegisterCallback(
      callback_intf::Callback{2, CallbackRecorder::Handler}));
}

TEST_CASE("Callbacks persist and fire on every matching message",
          "[callback]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;
  recorder.returnValues = false;

  DefaultMessage message;
  message.RegisterCallback(callback_intf::Callback{7, CallbackRecorder::Handler});

  message.Feed("!7;");
  message.Update();
  message.ClearNewData();

  message.Feed("!7;");
  message.Update();

  REQUIRE(recorder.callCount == 2);

  CallbackRecorder::active = nullptr;
}

// New facade behavior from the phase-2 overflow fix: a frame with more args
// than MAX_ARGS is dropped (no new-data flag, no dispatch) instead of the
// original out-of-bounds write.
TEST_CASE("Frame with too many args is dropped", "[parser][codec]") {
  CallbackRecorder recorder;
  CallbackRecorder::active = &recorder;
  recorder.returnValues = false;

  LoopbackMessage<64, 2, 2> message; // capacity for two args
  message.RegisterCallback(
      callback_intf::Callback{5, CallbackRecorder::Handler});

  message.Feed("!5,1,2,3;");
  message.Update();

  REQUIRE_FALSE(message.IsNewData()); // dropped, not dispatched
  REQUIRE(recorder.callCount == 0);

  // A subsequent valid frame still parses and dispatches normally.
  message.Feed("!5,1;");
  message.Update();

  REQUIRE(message.IsNewData());
  REQUIRE(message.GetPopulatedArgs() == 2);
  REQUIRE(recorder.callCount == 1);

  CallbackRecorder::active = nullptr;
}