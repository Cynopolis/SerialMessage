/**
 * @file test_telnet_byte_source.cpp
 * @brief Tests for the TelnetByteSource staging semantics.
 *
 * SetString() snapshots the text: ESPTelnet hands its input std::string by
 * value, so the staged bytes must survive the callback returning.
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
          "[telnet][driver]") {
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