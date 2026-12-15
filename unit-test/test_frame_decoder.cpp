/**
 * @file test_frame_decoder.cpp
 * @brief Direct tests for the FrameDecoder framing layer, extracted from
 * Message::readSerial() in phase 1 of the separation-of-concerns refactor.
 *
 * These tests pin the decoder's contract in isolation (bytes in, frames
 * out); the facade-level behavior stays covered by test_message_parser.cpp.
 */
#include <catch2/catch_test_macros.hpp>
#include <cstring>

#include "frame-decoder.h"

using TinyDecoder = FrameDecoder<8>;   // max intact frame: 7 chars
using BigDecoder = FrameDecoder<64>;

namespace {
/**
 * @brief Feed every character of a string into a decoder
 * @param decoder the decoder under test
 * @param bytes the NUL-terminated byte sequence to feed
 */
template <uint32_t Capacity>
void feed(FrameDecoder<Capacity> &decoder, const char *bytes) {
  for (const char *p = bytes; *p != '\0'; ++p) {
    decoder.ProcessByte(*p);
  }
}
} // namespace

TEST_CASE("A complete frame is emitted on the end marker", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!128,4096;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "128,4096") == 0);
  REQUIRE(decoder.FrameLength() == 8);
}

TEST_CASE("A frame is not ready before the end marker", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!128,");
  REQUIRE_FALSE(decoder.FrameReady());

  decoder.ProcessByte('4');
  decoder.ProcessByte('0');
  decoder.ProcessByte('9');
  decoder.ProcessByte('6');
  REQUIRE_FALSE(decoder.FrameReady());

  decoder.ProcessByte(';');
  REQUIRE(decoder.FrameReady());
}

TEST_CASE("Bytes before the start marker are ignored", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "garbage!42;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "42") == 0);
}

TEST_CASE("Empty frame delivers a zero-length payload", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(decoder.FrameLength() == 0);
  REQUIRE(std::strcmp(decoder.FrameData(), "") == 0);
}

TEST_CASE("ClearFrame releases the frame and re-arms the decoder",
          "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1;");
  REQUIRE(decoder.FrameReady());

  decoder.ClearFrame();
  REQUIRE_FALSE(decoder.FrameReady());

  feed(decoder, "!2;");
  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "2") == 0);
}

TEST_CASE("ProcessByte is ignored while a frame is ready", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1;");
  REQUIRE(decoder.FrameReady());

  // Facades must stop feeding on FrameReady() and only resume after
  // ClearFrame(); stray bytes in COMPLETE state must not corrupt anything.
  feed(decoder, "!ignored;");
  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "1") == 0);

  decoder.ClearFrame();
  feed(decoder, "!next;");
  REQUIRE(std::strcmp(decoder.FrameData(), "next") == 0);
}

TEST_CASE("Frame of exactly capacity-1 characters survives intact",
          "[decoder][buffer]") {
  TinyDecoder decoder; // 8-byte buffer, max intact frame 7 chars

  feed(decoder, "!1234567;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(decoder.FrameLength() == 7);
  REQUIRE(std::strcmp(decoder.FrameData(), "1234567") == 0);
}

// Known quirk preserved from readSerial(): over-long frames don't grow the
// buffer; the last slot is overwritten by excess characters. The frame still
// terminates and stays in bounds.
TEST_CASE("Over-long frame clamps without overrun", "[decoder][buffer]") {
  TinyDecoder decoder;

  feed(decoder, "!12345678901234,1;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(decoder.FrameLength() <= 7);
  // NUL-terminated and in bounds: strlen matches the reported length.
  REQUIRE(std::strlen(decoder.FrameData()) == decoder.FrameLength());
  // The first seven characters are retained; the excess overwrote the tail.
  REQUIRE(std::strncmp(decoder.FrameData(), "1234567", 7) == 0);
}

// Known quirk: inside a frame, a second start marker is not special — it is
// just another payload character.
TEST_CASE("Start marker inside a frame is appended as data",
          "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1!2;");

  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "1!2") == 0);
}

TEST_CASE("Multiple frames decode back-to-back", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1,2;!3,4;!5;");
  REQUIRE(decoder.FrameReady());
  REQUIRE(std::strcmp(decoder.FrameData(), "1,2") == 0);

  decoder.ClearFrame();
  feed(decoder, "!3,4;");
  REQUIRE(std::strcmp(decoder.FrameData(), "3,4") == 0);

  decoder.ClearFrame();
  feed(decoder, "!5;");
  REQUIRE(std::strcmp(decoder.FrameData(), "5") == 0);
}
// Review issue 1 (known quirk, deliberately left unfixed): an over-long
// frame currently completes as a silently corrupted frame. The intended
// contract is that a frame exceeding the buffer is dropped, never delivered
// as valid data. This test fails until the quirk is fixed.
TEST_CASE("An over-long frame is dropped instead of delivered corrupted",
          "[decoder]") {
  TinyDecoder decoder; // capacity 8: max intact payload is 7 characters

  // 9-character payload overflows the buffer; the end marker must not
  // produce a frame.
  feed(decoder, "!123456789;");

  REQUIRE_FALSE(decoder.FrameReady());
}
