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
  DefaultMessage msg;
  msg.Init(115200);

  msg.Feed("!128,4096,-1;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 3);
  REQUIRE(msg.GetMaxArgs() == 8);
  REQUIRE(msg.GetArgs()[0] == 128);
  REQUIRE(msg.GetArgs()[1] == 4096);
  REQUIRE(msg.GetArgs()[2] == -1);
}

TEST_CASE("Bytes before the start marker are ignored", "[parser]") {
  DefaultMessage msg;

  msg.Feed("garbage!42,7;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 2);
  REQUIRE(msg.GetArgs()[0] == 42);
  REQUIRE(msg.GetArgs()[1] == 7);
}

TEST_CASE("Incomplete message is not delivered until the end marker",
          "[parser]") {
  DefaultMessage msg;

  // No end marker yet: nothing to deliver.
  msg.Feed("!7,");
  msg.Update();
  REQUIRE_FALSE(msg.IsNewData());

  // Feed the rest later (e.g. bytes arriving across reads); the partial
  // payload is retained and the message completes.
  msg.Feed("2;");
  msg.Update();
  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 2);
  REQUIRE(msg.GetArgs()[0] == 7);
  REQUIRE(msg.GetArgs()[1] == 2);
}

TEST_CASE("Update with no incoming data is a no-op", "[parser]") {
  DefaultMessage msg;

  msg.Update();
  REQUIRE_FALSE(msg.IsNewData());
}

TEST_CASE("Two messages in one stream are delivered on separate updates",
          "[parser]") {
  DefaultMessage msg;

  msg.Feed("!1,2;");
  msg.Update();
  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 2);
  REQUIRE(msg.GetArgs()[0] == 1);

  msg.ClearNewData();
  REQUIRE_FALSE(msg.IsNewData());

  msg.Feed("!3,4;");
  msg.Update();
  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 2);
  REQUIRE(msg.GetArgs()[0] == 3);
  REQUIRE(msg.GetArgs()[1] == 4);
}

TEST_CASE("ClearNewData clears the flag", "[parser]") {
  DefaultMessage msg;

  msg.Feed("!5;");
  msg.Update();
  REQUIRE(msg.IsNewData());

  msg.ClearNewData();
  REQUIRE_FALSE(msg.IsNewData());
}

TEST_CASE("Empty payload delivers zero args", "[parser]") {
  DefaultMessage msg;

  msg.Feed("!;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 0);
}

// NOTE: strtok() collapses consecutive commas, so "!,1,2;" yields two args,
// not three. This is existing behavior the refactor must preserve (or
// deliberately change).
TEST_CASE("Consecutive commas are collapsed by strtok", "[parser]") {
  DefaultMessage msg;

  msg.Feed("!,1,2;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 2);
  REQUIRE(msg.GetArgs()[0] == 1);
  REQUIRE(msg.GetArgs()[1] == 2);
}

TEST_CASE("Payload exactly the size of the buffer is parsed intact",
          "[parser][buffer]") {
  // "1234567" is exactly SERIAL_BUFFER_SIZE (8) bytes including the \0 that
  // the end marker writes.
  SmallMessage msg;

  msg.Feed("!1234567;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() == 1);
  REQUIRE(msg.GetArgs()[0] == 1234567);
}

// Known quirk: an over-long payload does NOT overflow the buffer (the index
// is clamped at SERIAL_BUFFER_SIZE - 1), but the received characters are
// silently corrupted by repeated overwrites of the last slot. The message
// still terminates. The refactor should fix the corruption; this test only
// pins the "it terminates and stays in bounds" contract.
TEST_CASE("Over-long payload still terminates without overrun",
          "[parser][buffer]") {
  SmallMessage msg; // 8-byte buffer

  msg.Feed("!12345678901234,1;");
  msg.Update();

  REQUIRE(msg.IsNewData());
  REQUIRE(msg.GetPopulatedArgs() >= 1);
}

namespace {
struct CallbackRecorder {
  int callCount{0};
  uint32_t lastLength{0};
  int32_t lastFirstArg{0};
  bool returnValues; // what the handler returns

  static CallbackRecorder *active;

  static bool handler(const uint32_t *data, uint32_t length) {
    CallbackRecorder *r = active;
    r->callCount++;
    r->lastLength = length;
    r->lastFirstArg = static_cast<int32_t>(data[0]);
    return r->returnValues;
  }
};
CallbackRecorder *CallbackRecorder::active = nullptr;
} // namespace

TEST_CASE("Matching callback fires with parsed args", "[callback]") {
  CallbackRecorder rec;
  CallbackRecorder::active = &rec;
  rec.returnValues = false; // consumer clears manually

  DefaultMessage msg;
  REQUIRE(msg.RegisterCallback(callback_intf::Callback{128, CallbackRecorder::handler}));

  msg.Feed("!128,4096;");
  msg.Update();

  REQUIRE(rec.callCount == 1);
  REQUIRE(rec.lastLength == 2);
  REQUIRE(rec.lastFirstArg == 128);
  // Handler returned false: the consumer must clear the flag itself.
  REQUIRE(msg.IsNewData());

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Non-matching callback does not fire", "[callback]") {
  CallbackRecorder rec;
  CallbackRecorder::active = &rec;

  DefaultMessage msg;
  msg.RegisterCallback(callback_intf::Callback{128, CallbackRecorder::handler});

  msg.Feed("!999,1;");
  msg.Update();

  REQUIRE(rec.callCount == 0);
  REQUIRE(msg.IsNewData()); // untouched, consumer clears manually

  CallbackRecorder::active = nullptr;
}

TEST_CASE("Callback returning true auto-clears the new-data flag",
          "[callback]") {
  CallbackRecorder rec;
  CallbackRecorder::active = &rec;
  rec.returnValues = true;

  DefaultMessage msg;
  msg.RegisterCallback(callback_intf::Callback{1, CallbackRecorder::handler});

  msg.Feed("!1,2;");
  msg.Update();

  REQUIRE(rec.callCount == 1);
  REQUIRE_FALSE(msg.IsNewData());

  CallbackRecorder::active = nullptr;
}

TEST_CASE("RegisterCallback fails when the callback table is full",
          "[callback]") {
  LoopbackMessage<64, 8, 1> msg; // only room for one callback

  REQUIRE(msg.RegisterCallback(
      callback_intf::Callback{1, CallbackRecorder::handler}));
  REQUIRE_FALSE(msg.RegisterCallback(
      callback_intf::Callback{2, CallbackRecorder::handler}));
}

TEST_CASE("Callbacks persist and fire on every matching message",
          "[callback]") {
  CallbackRecorder rec;
  CallbackRecorder::active = &rec;
  rec.returnValues = false;

  DefaultMessage msg;
  msg.RegisterCallback(callback_intf::Callback{7, CallbackRecorder::handler});

  msg.Feed("!7;");
  msg.Update();
  msg.ClearNewData();

  msg.Feed("!7;");
  msg.Update();

  REQUIRE(rec.callCount == 2);

  CallbackRecorder::active = nullptr;
}