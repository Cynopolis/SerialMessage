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

#include <type_traits>

#include "callbacks/sized-callback-dispatcher.h"
#include "codecs/csv-codec.h"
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
   * @brief Register a callback function (always succeeds for this fake)
   * @param callback ignored
   * @return true always
   */
  bool RegisterCallback(const callbacks::Callback &) override { return true; }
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
  CsvCodec<8, 64> codec;
  SizedCallbackDispatcher<2> dispatcher;
  MessageParser composed(source, framing, codec, dispatcher);
  HandwrittenMessageable handwritten;

  // Stack-allocated container of base pointers: no template parameters, no
  // heap.
  Messageable *parsers[] = {&composed, &handwritten};

  // Virtual dispatch through the base pointers.
  REQUIRE(parsers[0]->Update() == Messageable::ParseResult::NO_DATA);
  REQUIRE(parsers[1]->Update() == Messageable::ParseResult::NO_DATA);
  REQUIRE(parsers[0]->RegisterCallback(callbacks::Callback{128, [](const callbacks::ArgsResult &) {}}));
  REQUIRE(parsers[1]->RegisterCallback(callbacks::Callback{128, [](const callbacks::ArgsResult &) {}}));
}

TEST_CASE("Full parse and callback flow through a Messageable reference", "[messageable]")
{
  static bool callbackFired = false;
  static int32_t seenFirstArg = 0;
  static uint32_t seenArgCount = 0;
  callbackFired = false;
  seenFirstArg = 0;
  seenArgCount = 0;

  LoopbackByteSource source;
  FrameDecoder<64> framing;
  CsvCodec<8, 64> codec;
  SizedCallbackDispatcher<2> dispatcher;
  MessageParser implementation(source, framing, codec, dispatcher);
  Messageable &parser = implementation;

  REQUIRE(parser.RegisterCallback(callbacks::Callback{128, +[](const callbacks::ArgsResult &result) -> void
                                           {
                                             seenArgCount = static_cast<uint32_t>(result.size());
                                             seenFirstArg = result.size() > 0 ? result[0] : 0;
                                             callbackFired = true;
                                           }}));

  source.Feed("!128,4096;");
  REQUIRE(parser.Update() == Messageable::ParseResult::OK);

  REQUIRE(callbackFired);
  REQUIRE(seenFirstArg == 128);
  REQUIRE(seenArgCount == 2);
}