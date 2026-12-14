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
  /**
   * @brief Initialize the Message object (no-op for the loopback fake)
   * @param baudRate ignored
   */
  void Init(uint32_t baudRate) override { (void)baudRate; }

  /** @brief Prints the args array (not needed by tests) */
  void PrintArgs() override { /* not needed by tests */ }

  /**
   * @brief Make the next bytes served by getChar() come from this string.
   * Resets the read position; the parser's internal buffer is untouched.
   * @param data the bytes to serve to the parser
   */
  void Feed(const char *data) {
    input = data;
    index = 0;
  }

protected:
  /**
   * @brief Read the next fed character
   * @return the next character of the fed string
   */
  char getChar() override { return input[index++]; }

  /**
   * @brief Check whether fed characters remain
   * @return true while unfeed characters remain in the string
   */
  uint32_t dataAvailable() override { return input[index] != '\0'; }

private:
  /** @brief The string currently being served to the parser. */
  const char *input{""};
  /** @brief Read position within the fed string. */
  uint32_t index{0};
};