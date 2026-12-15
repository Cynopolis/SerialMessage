/**
 * @file test_message_channel.cpp
 * @brief Tests for the type-tagged message dispatch channel: the
 * MessageTypeTag trait, the callbacks::MakeMessageCallback factory, and the
 * SizedCallbackDispatcher message table.
 */
#include <catch2/catch_test_macros.hpp>

#include "callbacks/sized-callback-dispatcher.h"
#include "codecs/message-type-tag.h"

#include <cstdint>

using MessageDispatcher = SizedCallbackDispatcher<1, 4>;

namespace
{
struct Temperature
{
  /**
  * @brief The temperature in degrees Celsius.
  */
  float value;
};

struct Pressure
{
  /**
  * @brief The pressure in pascals.
  */
  int32_t value;
};
} // namespace

TEST_CASE("Type tags are unique per type and stable", "[message-channel]")
{
  REQUIRE(MessageTypeTag<Temperature>::Value() != MessageTypeTag<Pressure>::Value());
  REQUIRE(MessageTypeTag<Temperature>::Value() == MessageTypeTag<Temperature>::Value());
}

TEST_CASE("A registered handler receives its own message type", "[message-channel]")
{
  MessageDispatcher dispatcher;
  Temperature received{};
  bool called = false;

  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      7, [&received, &called](const Temperature &message) {
        received = message;
        called = true;
      })));

  const Temperature message{21.5f};
  dispatcher.DispatchMessage(&message, MessageTypeTag<Temperature>::Value());

  REQUIRE(called);
  REQUIRE(received.value == 21.5f);
}

TEST_CASE("A handler is skipped when the message type does not match", "[message-channel]")
{
  MessageDispatcher dispatcher;
  bool called = false;

  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      1, [&called](const Temperature &) { called = true; })));

  const Pressure message{1013};
  dispatcher.DispatchMessage(&message, MessageTypeTag<Pressure>::Value());

  REQUIRE_FALSE(called);
}

TEST_CASE("A null-tag callback matches any message type", "[message-channel]")
{
  MessageDispatcher dispatcher;
  int calls = 0;

  const callbacks::MessageCallback anyType{9, nullptr, [&calls](const void *) { calls++; }};
  REQUIRE(dispatcher.RegisterMessageCallback(anyType));

  const Temperature temperature{1.0f};
  const Pressure pressure{2};
  dispatcher.DispatchMessage(&temperature, MessageTypeTag<Temperature>::Value());
  dispatcher.DispatchMessage(&pressure, MessageTypeTag<Pressure>::Value());

  REQUIRE(calls == 2);
}

TEST_CASE("Only matching handlers run among several registrations", "[message-channel]")
{
  MessageDispatcher dispatcher;
  int temperatureCalls = 0;
  int pressureCalls = 0;

  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      1, [&temperatureCalls](const Temperature &) { temperatureCalls++; })));
  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Pressure>(
      2, [&pressureCalls](const Pressure &) { pressureCalls++; })));

  const Pressure message{1013};
  dispatcher.DispatchMessage(&message, MessageTypeTag<Pressure>::Value());

  REQUIRE(temperatureCalls == 0);
  REQUIRE(pressureCalls == 1);
}

TEST_CASE("Message registration fails once the table is full", "[message-channel]")
{
  SizedCallbackDispatcher<1, 1> dispatcher;

  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      1, [](const Temperature &) {})));
  REQUIRE_FALSE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      2, [](const Temperature &) {})));
}

TEST_CASE("A default-constructed message callback is skipped, not invoked", "[message-channel]")
{
  MessageDispatcher dispatcher;

  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MessageCallback{}));

  // Reaching here without throwing proves the empty std::function was
  // skipped rather than called.
  const Temperature message{0.0f};
  dispatcher.DispatchMessage(&message, MessageTypeTag<Temperature>::Value());
}

TEST_CASE("The message channel and the argument channel are independent",
          "[message-channel]")
{
  MessageDispatcher dispatcher;
  int argumentCalls = 0;
  int messageCalls = 0;

  REQUIRE(dispatcher.Register(callbacks::Callback{42, [&argumentCalls](const callbacks::ArgsResult &) {
            argumentCalls++;
          }}));
  REQUIRE(dispatcher.RegisterMessageCallback(callbacks::MakeMessageCallback<Temperature>(
      42, [&messageCalls](const Temperature &) { messageCalls++; })));

  const std::span<const int32_t> args{};
  dispatcher.Dispatch(args, 42);
  REQUIRE(argumentCalls == 1);
  REQUIRE(messageCalls == 0);

  const Temperature message{0.0f};
  dispatcher.DispatchMessage(&message, MessageTypeTag<Temperature>::Value());
  REQUIRE(argumentCalls == 1);
  REQUIRE(messageCalls == 1);
}