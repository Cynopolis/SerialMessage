/**
 * @file test_length_prefix_framing.cpp
 * @brief Direct tests for the LengthPrefixedFraming binary framing layer:
 * length headers, opaque payloads, exact overlong resync, and the pump
 * contract shared with the marker-delimited framing.
 */
#include <catch2/catch_test_macros.hpp>

#include "framing/length-prefix-frame-decoder.h"

#include <cstdint>
#include <string>
#include <vector>

using SmallFraming = LengthPrefixedFraming<8>;  // max intact payload: 8 bytes
using BigFraming = LengthPrefixedFraming<64>;

namespace
{
/**
 * @brief Feed every byte of a vector into a framing
 * @param framing the framing under test
 * @param bytes the bytes to feed
 */
template <uint32_t Capacity>
void feed(LengthPrefixedFraming<Capacity> &framing, const std::vector<uint8_t> &bytes)
{
  for (const uint8_t byte : bytes)
  {
    framing.ProcessByte(byte);
  }
}

/**
 * @brief View a completed frame as text (the tested payloads are ASCII)
 * @param framing the framing holding the completed frame
 * @return the frame bytes as a string
 */
template <uint32_t Capacity>
std::string frameAsString(const LengthPrefixedFraming<Capacity> &framing)
{
  const std::span<const uint8_t> frame = framing.FrameData();
  return std::string(reinterpret_cast<const char *>(frame.data()), frame.size());
}
} // namespace

TEST_CASE("A complete frame is emitted once the payload arrives", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {3, 'a', 'b', 'c'});

  REQUIRE(framing.FrameReady());
  REQUIRE(frameAsString(framing) == "abc");
  REQUIRE(framing.FrameData().size() == 3);
}

TEST_CASE("A frame is not ready before the last payload byte", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {3, 'a', 'b'});
  REQUIRE_FALSE(framing.FrameReady());

  framing.ProcessByte('c');
  REQUIRE(framing.FrameReady());
}

TEST_CASE("A zero-length header delivers an empty frame", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {0});

  REQUIRE(framing.FrameReady());
  REQUIRE(framing.FrameData().size() == 0);
  REQUIRE(frameAsString(framing) == "");
}

TEST_CASE("Opaque bytes survive, including delimiter-like values", "[length-prefix]")
{
  BigFraming framing;

  // 0x00, '!' and ';' are meaningless to this framing; only the header and
  // the byte count matter.
  feed(framing, {4, 0x00, '!', ';', 0xFF});

  REQUIRE(framing.FrameReady());
  REQUIRE(framing.FrameData().size() == 4);
  const std::span<const uint8_t> data = framing.FrameData();
  REQUIRE(data[0] == 0x00);
  REQUIRE(data[1] == '!');
  REQUIRE(data[2] == ';');
  REQUIRE(data[3] == 0xFF);
}

TEST_CASE("Multiple frames decode back-to-back", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {2, 'a', 'b', 3, 'x', 'y', 'z'});
  REQUIRE(frameAsString(framing) == "ab");

  framing.ClearFrame();
  feed(framing, {3, 'x', 'y', 'z'});
  REQUIRE(frameAsString(framing) == "xyz");
}

TEST_CASE("ClearFrame releases the frame and re-arms the framing", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {1, 'a'});
  REQUIRE(framing.FrameReady());

  framing.ClearFrame();
  REQUIRE_FALSE(framing.FrameReady());

  feed(framing, {1, 'b'});
  REQUIRE(framing.FrameReady());
  REQUIRE(frameAsString(framing) == "b");
}

TEST_CASE("ProcessByte is ignored while a frame is ready", "[length-prefix]")
{
  BigFraming framing;

  feed(framing, {1, 'a'});
  REQUIRE(framing.FrameReady());

  // The parser stops feeding on FrameReady(); stray bytes must not corrupt
  // the held frame.
  feed(framing, {9, 's', 't', 'r', 'a', 'y', '!', '!', '!', '!'});
  REQUIRE(framing.FrameReady());
  REQUIRE(frameAsString(framing) == "a");

  framing.ClearFrame();
  feed(framing, {1, 'b'});
  REQUIRE(frameAsString(framing) == "b");
}

TEST_CASE("A payload of exactly capacity survives intact", "[length-prefix][buffer]")
{
  SmallFraming framing; // 8-byte buffer

  feed(framing, {8, '1', '2', '3', '4', '5', '6', '7', '8'});

  REQUIRE(framing.FrameReady());
  REQUIRE(framing.FrameData().size() == 8);
  REQUIRE(frameAsString(framing) == "12345678");
}

TEST_CASE("An oversized frame is skipped exactly and framing resumes", "[length-prefix][buffer]")
{
  SmallFraming framing; // 8-byte buffer; a 9-byte declaration is oversized

  std::vector<uint8_t> oversized{9};
  oversized.insert(oversized.end(), 9, '!'); // the declared payload bytes
  feed(framing, oversized);

  REQUIRE_FALSE(framing.FrameReady());

  // The framing skipped exactly 9 bytes and is back to IDLE: a subsequent
  // intact frame still decodes, with no resync ambiguity.
  feed(framing, {2, 'o', 'k'});
  REQUIRE(framing.FrameReady());
  REQUIRE(frameAsString(framing) == "ok");
}

TEST_CASE("A 255-byte declaration against a large buffer is honored", "[length-prefix][buffer]")
{
  LengthPrefixedFraming<255> framing;

  std::vector<uint8_t> frame{255};
  frame.insert(frame.end(), 255, 'x');
  feed(framing, frame);

  REQUIRE(framing.FrameReady());
  REQUIRE(framing.FrameData().size() == 255);
}