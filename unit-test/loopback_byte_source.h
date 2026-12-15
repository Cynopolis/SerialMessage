/**
 * @file loopback_byte_source.h
 * @brief In-memory ByteSource used by the unit tests.
 *
 * Serves bytes from a C string so tests can "feed" data into a real
 * MessageParser without any hardware.
 */
#pragma once

#include "byte-source.h"
#include <cstdint>

class LoopbackByteSource : public ByteSource
{
public:
  /**
   * @brief Make the next bytes served by read() come from this string
   * @param data the bytes to serve to the parser; resets the read position
   */
  void Feed(const char *data)
  {
    input = data;
    index = 0;
  }

  /**
   * @brief Check whether fed characters remain
   * @return true while unread characters remain in the string
   */
  bool available() override { return input[index] != '\0'; }

  /**
   * @brief Read the next fed character
   * @return the next character of the fed string
   */
  char read() override { return input[index++]; }

private:
  /**
  * @brief The string currently being served to the parser.
  */
  const char *input{""};
  /**
  * @brief Read position within the fed string.
  */
  uint32_t index{0};
};