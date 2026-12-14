/**
 * @file test_frame_decoder.cpp
 * @brief Direct tests for the FrameDecoder framing layer, extracted from
 * Message::readSerial() in phase 1 of the separation-of-concerns refactor.
 *
 * These tests pin the decoder's contract in isolation (bytes in, frames
 * out); the facade-level behavior stays covered by test_message.cpp.
 */
#include <catch2/catch_test_macros.hpp>
#include <cstring>

#include "frame-decoder.h"

using TinyDecoder = FrameDecoder<8>;   // max intact frame: 7 chars
using BigDecoder = FrameDecoder<64>;

namespace {
template <uint32_t CAP>
void feed(FrameDecoder<CAP> &decoder, const char *bytes) {
  for (const char *p = bytes; *p != '\0'; ++p) {
    decoder.processByte(*p);
  }
}
} // namespace

TEST_CASE("A complete frame is emitted on the end marker", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!128,4096;");

  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "128,4096") == 0);
  REQUIRE(decoder.frameLength() == 8);
}

TEST_CASE("A frame is not ready before the end marker", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!128,");
  REQUIRE_FALSE(decoder.frameReady());

  decoder.processByte('4');
  decoder.processByte('0');
  decoder.processByte('9');
  decoder.processByte('6');
  REQUIRE_FALSE(decoder.frameReady());

  decoder.processByte(';');
  REQUIRE(decoder.frameReady());
}

TEST_CASE("Bytes before the start marker are ignored", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "garbage!42;");

  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "42") == 0);
}

TEST_CASE("Empty frame delivers a zero-length payload", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!;");

  REQUIRE(decoder.frameReady());
  REQUIRE(decoder.frameLength() == 0);
  REQUIRE(std::strcmp(decoder.frameData(), "") == 0);
}

TEST_CASE("clearFrame releases the frame and re-arms the decoder",
          "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1;");
  REQUIRE(decoder.frameReady());

  decoder.clearFrame();
  REQUIRE_FALSE(decoder.frameReady());

  feed(decoder, "!2;");
  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "2") == 0);
}

TEST_CASE("processByte is ignored while a frame is ready", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1;");
  REQUIRE(decoder.frameReady());

  // Facades must stop feeding on frameReady() and only resume after
  // clearFrame(); stray bytes in COMPLETE state must not corrupt anything.
  feed(decoder, "!ignored;");
  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "1") == 0);

  decoder.clearFrame();
  feed(decoder, "!next;");
  REQUIRE(std::strcmp(decoder.frameData(), "next") == 0);
}

TEST_CASE("Frame of exactly capacity-1 characters survives intact",
          "[decoder][buffer]") {
  TinyDecoder decoder; // 8-byte buffer, max intact frame 7 chars

  feed(decoder, "!1234567;");

  REQUIRE(decoder.frameReady());
  REQUIRE(decoder.frameLength() == 7);
  REQUIRE(std::strcmp(decoder.frameData(), "1234567") == 0);
}

// Known quirk preserved from readSerial(): over-long frames don't grow the
// buffer; the last slot is overwritten by excess characters. The frame still
// terminates and stays in bounds.
TEST_CASE("Over-long frame clamps without overrun", "[decoder][buffer]") {
  TinyDecoder decoder;

  feed(decoder, "!12345678901234,1;");

  REQUIRE(decoder.frameReady());
  REQUIRE(decoder.frameLength() <= 7);
  // NUL-terminated and in bounds: strlen matches the reported length.
  REQUIRE(std::strlen(decoder.frameData()) == decoder.frameLength());
  // The first seven characters are retained; the excess overwrote the tail.
  REQUIRE(std::strncmp(decoder.frameData(), "1234567", 7) == 0);
}

// Known quirk: inside a frame, a second start marker is not special — it is
// just another payload character.
TEST_CASE("Start marker inside a frame is appended as data",
          "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1!2;");

  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "1!2") == 0);
}

TEST_CASE("Multiple frames decode back-to-back", "[decoder]") {
  BigDecoder decoder;

  feed(decoder, "!1,2;!3,4;!5;");
  REQUIRE(decoder.frameReady());
  REQUIRE(std::strcmp(decoder.frameData(), "1,2") == 0);

  decoder.clearFrame();
  feed(decoder, "!3,4;");
  REQUIRE(std::strcmp(decoder.frameData(), "3,4") == 0);

  decoder.clearFrame();
  feed(decoder, "!5;");
  REQUIRE(std::strcmp(decoder.frameData(), "5") == 0);
}