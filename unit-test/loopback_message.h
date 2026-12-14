/**
 * @file loopback_message.h
 * @brief In-memory Message implementation used by the unit tests.
 *
 * Implements the protected getChar()/dataAvailable() hooks over a C string so
 * tests can "feed" bytes into a real Message<...> without any hardware.
 */
#pragma once

#include "message.h"

template <uint32_t BUF, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
class LoopbackMessage : public Message<BUF, MAX_ARGS, MAX_CALLBACKS> {
public:
  void Init(uint32_t baudRate) override { (void)baudRate; }

  void PrintArgs() override { /* not needed by tests */ }

  /**
   * @brief Make the next bytes served by getChar() come from this string.
   * Resets the read position; the parser's internal buffer is untouched.
   */
  void Feed(const char *data) {
    input = data;
    index = 0;
  }

protected:
  char getChar() override { return input[index++]; }

  uint32_t dataAvailable() override { return input[index] != '\0'; }

private:
  const char *input{""};
  uint32_t index{0};
};