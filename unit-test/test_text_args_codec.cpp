/**
 * @file test_text_args_codec.cpp
 * @brief Direct tests for the TextArgsCodec payload layer, extracted from
 * Message::parseData() in phase 2 of the separation-of-concerns refactor.
 *
 * Pins the historic strtok()/atoi behaviors and the new too-many-args error
 * status (the original code wrote out of bounds in that case).
 */
#include <catch2/catch_test_macros.hpp>
#include <cstdint>

#include "codecs/text-args-codec.h"

using SmallCodec = TextArgsCodec<2, 16>; // capacity for two args
using BigCodec = TextArgsCodec<8, 64>;

/**
 * @brief View a NUL-terminated test string as frame bytes
 * @param text the frame text
 * @return the text as the opaque byte buffer the codec expects
 */
const uint8_t *frameBytes(const char *text)
{
  return reinterpret_cast<const uint8_t *>(text);
}

TEST_CASE("Decodes comma-separated int32 args", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes("128,4096,-1"), 11) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 3);
  REQUIRE(codec.Args()[0] == 128);
  REQUIRE(codec.Args()[1] == 4096);
  REQUIRE(codec.Args()[2] == -1);
  REQUIRE(codec.MaxArgs() == 8);
}

TEST_CASE("Empty frame decodes to zero args", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes(""), 0) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 0);
  REQUIRE(codec.MessageId() == 0); // hardened: old code read args[0] garbage
}

// Historic strtok() behavior, pinned by design: consecutive commas collapse,
// so ",1,2" yields two args, not three.
TEST_CASE("Consecutive commas are collapsed", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes(",1,2"), 4) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 2);
  REQUIRE(codec.Args()[0] == 1);
  REQUIRE(codec.Args()[1] == 2);
}

TEST_CASE("Non-numeric tokens parse via atoi prefix semantics", "[codec]")
{
  BigCodec codec;

  // atoi("1!2") == 1: digits up to the first non-digit win. Historic quirk.
  REQUIRE(codec.Decode(frameBytes("1!2,7"), 5) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 2);
  REQUIRE(codec.Args()[0] == 1);
  REQUIRE(codec.Args()[1] == 7);
}

TEST_CASE("messageId is the first parsed arg", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes("128,4096"), 8) == DecodeStatus::OK);
  REQUIRE(codec.MessageId() == 128);
}

TEST_CASE("Too many args returns an error instead of overflowing", "[codec]")
{
  SmallCodec codec; // capacity 2

  REQUIRE(codec.Decode(frameBytes("1,2,3"), 5) == DecodeStatus::TOO_MANY_ARGS);
  // The args parsed before capacity are kept; nothing is written past it.
  REQUIRE(codec.Args().size() == 2);
  REQUIRE(codec.Args()[0] == 1);
  REQUIRE(codec.Args()[1] == 2);
}

TEST_CASE("Exactly maxArgs tokens decode fine", "[codec]")
{
  SmallCodec codec;

  REQUIRE(codec.Decode(frameBytes("1,2"), 3) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 2);
}

TEST_CASE("Decoding a new frame replaces the previous result", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes("1,2,3"), 5) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 3);

  REQUIRE(codec.Decode(frameBytes("9"), 1) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 1);
  REQUIRE(codec.Args()[0] == 9);
  REQUIRE(codec.MessageId() == 9);
}

TEST_CASE("A TOO_MANY_ARGS frame followed by a valid one recovers", "[codec]")
{
  SmallCodec codec;

  REQUIRE(codec.Decode(frameBytes("1,2,3,4"), 7) == DecodeStatus::TOO_MANY_ARGS);
  REQUIRE(codec.Decode(frameBytes("5"), 1) == DecodeStatus::OK);
  REQUIRE(codec.Args().size() == 1);
  REQUIRE(codec.Args()[0] == 5);
}
// Tokens that do not fit an int32 saturate at the int32 limits instead of
// invoking atoi()'s undefined overflow behavior.
TEST_CASE("Out-of-range values saturate at the int32 limits", "[codec]")
{
  BigCodec codec;

  REQUIRE(codec.Decode(frameBytes("2147483648"), 10) == DecodeStatus::OK); // INT32_MAX + 1
  REQUIRE(codec.Args()[0] == INT32_MAX);

  REQUIRE(codec.Decode(frameBytes("-2147483649"), 11) == DecodeStatus::OK); // INT32_MIN - 1
  REQUIRE(codec.Args()[0] == INT32_MIN);

  REQUIRE(codec.Decode(frameBytes("99999999999999999999"), 20) == DecodeStatus::OK);
  REQUIRE(codec.Args()[0] == INT32_MAX);
}
