/**
 * @file test_messageable.cpp
 * @brief Tests for the Messageable type-erased interface: it must be usable
 * as the container/base type so consumers never name the concrete parser
 * composition (framing, codec, dispatcher).
 *
 * The heap is banned project-wide (STANDARDS.md), so these tests exercise
 * polymorphism through stack-allocated objects and base pointers/references;
 * the safety of deleting through a Messageable pointer is guaranteed by a
 * compile-time assertion instead of a runtime test.
 */
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <span>
#include <type_traits>

#include "callbacks/callback-dispatcher.h"
#include "codecs/text-args-codec.h"
#include "framing/frame-decoder.h"
#include "loopback_byte_source.h"
#include "message-parser.h"
#include "messageable.h"

namespace
{
/**
 * @brief A hand-written Messageable implementation that is NOT a
 * MessageParser. Consumers must be able to mix it with composed parsers.
 */
class HandwrittenMessageable : public Messageable
{
public:
  /**
  * @brief Update the parser (always reports no data for this fake)
  */
  Messageable::ParseResult Update() override { return Messageable::ParseResult::NO_DATA; }
  /**
   * @brief Return a view of the args array
   * @return a view over the single reported arg
   */
  std::span<const int32_t> GetArgs() override { return {args.data(), 1}; }
  /**
   * @brief Returns the capacity of the args array
   * @return the fixed capacity of this fake (4)
   */
  uint32_t GetMaxArgs() override { return 4; }
  /**
   * @brief Returns the number of args populated by the most recent frame
   * @return always 1 for this fake
   */
  uint32_t GetPopulatedArgs() override { return 1; }
  /**
   * @brief Register a callback function (always succeeds for this fake)
   * @param callback ignored
   * @return true always
   */
  bool RegisterCallback(const Callback &) override { return true; }

  /**
   * @brief Set the single argument this fake reports
   * @param value the argument value
   */
  void SetArgs(int32_t value) { args[0] = value; }

private:
  /**
  * @brief Storage for the single reported argument.
  */
  std::array<int32_t, 4> args{};
};
} // namespace

TEST_CASE("MessageParser is-a Messageable", "[messageable]")
{
  STATIC_REQUIRE(std::is_base_of<Messageable, MessageParser>::value);
  STATIC_REQUIRE(std::is_convertible<MessageParser *, Messageable *>::value);
}

// Consumers hold Messageable pointers to polymorphic objects, so deleting
// through the base must be well-defined. Checked at compile time because
// exercising it at runtime would require the banned heap.
TEST_CASE("Messageable has a virtual destructor", "[messageable]")
{
  STATIC_REQUIRE(std::has_virtual_destructor<Messageable>::value);
}

TEST_CASE("Messageable works as a container type", "[messageable]")
{
  LoopbackByteSource source;
  FrameDecoder<64> framing;
  TextArgsCodec<8, 64> codec;
  CallbackDispatcher<2> dispatcher;
  MessageParser composed(source, framing, codec, dispatcher);
  HandwrittenMessageable handwritten;

  // Stack-allocated container of base pointers: no template parameters, no
  // heap.
  Messageable *parsers[] = {&composed, &handwritten};

  // Virtual dispatch through the base pointers.
  REQUIRE(parsers[0]->GetMaxArgs() == 8);
  REQUIRE(parsers[1]->GetMaxArgs() == 4);
  REQUIRE(parsers[0]->Update() == Messageable::ParseResult::NO_DATA);
  REQUIRE(parsers[1]->Update() == Messageable::ParseResult::NO_DATA);
}

TEST_CASE("Full parse and callback flow through a Messageable reference", "[messageable]")
{
  static bool callbackFired = false;
  static int32_t seenFirstArg = 0;
  callbackFired = false;
  seenFirstArg = 0;

  LoopbackByteSource source;
  FrameDecoder<64> framing;
  TextArgsCodec<8, 64> codec;
  CallbackDispatcher<2> dispatcher;
  MessageParser implementation(source, framing, codec, dispatcher);
  Messageable &parser = implementation;

  REQUIRE(parser.RegisterCallback(Callback{128, +[](const ArgsResult &result) -> void
                                           {
                                             seenFirstArg = result.size() > 0 ? result[0] : 0;
                                             callbackFired = true;
                                           }}));

  source.Feed("!128,4096;");
  REQUIRE(parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(callbackFired);
  REQUIRE(seenFirstArg == 128);
  REQUIRE(parser.GetPopulatedArgs() == 2);
}