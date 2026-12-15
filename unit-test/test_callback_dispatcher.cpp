/**
 * @file test_callback_dispatcher.cpp
 * @brief Direct tests for the CallbackDispatcher layer, extracted from
 * Message::callCallback() in phase 3 of the separation-of-concerns refactor.
 */
#include <catch2/catch_test_macros.hpp>

#include "callbacks/callback-dispatcher.h"

using SingleDispatcher = CallbackDispatcher<1>;
using SmallDispatcher = CallbackDispatcher<2>;

TEST_CASE("Dispatch invokes the handler registered for the message ID", "[dispatcher]")
{
  SmallDispatcher dispatcher;
  int callCount = 0;
  int32_t seenFirstArg = 0;

  // Capturing lambdas are the reason handlers are std::function.
  dispatcher.Register(Callback{128, [&callCount, &seenFirstArg](const ArgsResult &result)
                               {
                                 callCount++;
                                 seenFirstArg = result.size() > 0 ? result[0] : 0;
                               }});

  const int32_t args[] = {128, 4096};
  dispatcher.Dispatch(args, 128);

  REQUIRE(callCount == 1);
  REQUIRE(seenFirstArg == 128);
  REQUIRE(dispatcher.Count() == 1);
}

TEST_CASE("Non-matching message IDs are not dispatched", "[dispatcher]")
{
  SmallDispatcher dispatcher;
  int callCount = 0;
  dispatcher.Register(Callback{128, [&callCount](const ArgsResult &) { callCount++; }});

  const int32_t args[] = {999, 1};
  dispatcher.Dispatch(args, 999);

  REQUIRE(callCount == 0);
}

TEST_CASE("Every handler for a matching ID fires", "[dispatcher]")
{
  CallbackDispatcher<4> dispatcher;
  int firstHandlerCalls = 0;
  int secondHandlerCalls = 0;

  dispatcher.Register(
      Callback{7, [&firstHandlerCalls](const ArgsResult &) { firstHandlerCalls++; }});
  dispatcher.Register(
      Callback{7, [&secondHandlerCalls](const ArgsResult &) { secondHandlerCalls++; }});

  const int32_t args[] = {7};
  dispatcher.Dispatch(args, 7);

  REQUIRE(firstHandlerCalls == 1);
  REQUIRE(secondHandlerCalls == 1);
}

TEST_CASE("Registration fails once the table is full", "[dispatcher]")
{
  SingleDispatcher dispatcher;
  int callCount = 0;

  REQUIRE(dispatcher.Register(Callback{1, [&callCount](const ArgsResult &) { callCount++; }}));
  REQUIRE_FALSE(
      dispatcher.Register(Callback{2, [&callCount](const ArgsResult &) { callCount++; }}));

  // The rejected ID never fires; the accepted one still does.
  const int32_t args[] = {2};
  dispatcher.Dispatch(args, 2);
  REQUIRE(callCount == 0);

  const int32_t argsOne[] = {1};
  dispatcher.Dispatch(argsOne, 1);
  REQUIRE(callCount == 1);
}

TEST_CASE("A handler with no function is skipped, not called", "[dispatcher]")
{
  SingleDispatcher dispatcher;

  // A default-constructed handler must not crash the pump.
  REQUIRE(dispatcher.Register(Callback{5, {}}));

  const int32_t args[] = {5};
  REQUIRE_NOTHROW(dispatcher.Dispatch(args, 5));
}

TEST_CASE("Handlers persist across dispatches", "[dispatcher]")
{
  SmallDispatcher dispatcher;
  int callCount = 0;
  dispatcher.Register(Callback{3, [&callCount](const ArgsResult &) { callCount++; }});

  for (int i = 0; i < 3; i++)
  {
    const int32_t args[] = {3};
    dispatcher.Dispatch(args, 3);
  }

  REQUIRE(callCount == 3);
}