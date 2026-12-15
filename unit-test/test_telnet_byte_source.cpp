/**
 * @file test_telnet_byte_source.cpp
 * @brief Tests for the TelnetByteSource staging semantics.
 *
 * Review issue 3 (deliberately left unfixed): SetString() stores the caller's
 * bare pointer, so staged bytes do not survive the caller's buffer (ESPTelnet
 * hands its std::string by value, making the natural wiring dangle after the
 * callback returns). The intended contract is that SetString() snapshots the
 * text. This test fails until the staging copies.
 */
#include <catch2/catch_test_macros.hpp>
#include <string>

#include "telnet-byte-source.h"

// Minimal definitions for the ESPTelnet methods the driver references; the
// fake headers only declare them and the test never calls Init().
void ESPTelnet::begin(int portNumber) { (void)portNumber; }
void ESPTelnet::onInputReceived(void (*callback)(std::string data)) {
  (void)callback;
}

TEST_CASE("Staged text is a snapshot, immune to later mutation of the source",
          "[telnet]") {
  TelnetByteSource source(nullptr);

  std::string staged = "!7,2;";
  source.SetString(staged.c_str());

  // Mutate the original buffer in place. A staging implementation that
  // copied would still serve the original text; the pointer-storing one
  // serves the mutated bytes.
  staged.assign(staged.size(), '#');

  REQUIRE(source.available());
  std::string drained;
  while (source.available()) {
    drained.push_back(source.read());
  }
  REQUIRE_FALSE(source.available());

  REQUIRE(drained == "!7,2;");
}