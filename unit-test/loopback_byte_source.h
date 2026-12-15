/**
 * @file loopback_byte_source.h
 * @brief In-memory ByteSource used by the unit tests.
 *
 * Serves bytes from memory so tests can "feed" data into a real
 * MessageParser without any hardware.
 */
#pragma once

#include "byte-source.h"
#include <cstdint>
#include <cstring>
#include <vector>

class LoopbackByteSource : public ByteSource
{
public:
  /**
   * @brief Make the next bytes served by read() come from this string
   * @param data the NUL-terminated text to serve to the parser; resets the
   * read position
   */
  void Feed(const char *data)
  {
    FeedBytes(std::vector<uint8_t>(data, data + std::strlen(data)));
  }

  /**
   * @brief Make the next bytes served by read() come from these bytes
   * @param bytes the bytes to serve to the parser; resets the read position
   */
  void FeedBytes(const std::vector<uint8_t> &bytes)
  {
    input = bytes;
    index = 0;
  }

  /**
   * @brief Check whether fed bytes remain
   * @return true while unread bytes remain
   */
  bool available() override { return index < input.size(); }

  /**
   * @brief Read the next fed byte
   * @return the next byte of the fed buffer
   */
  uint8_t read() override { return input[index++]; }

private:
  /**
  * @brief The bytes currently being served to the parser.
  */
  std::vector<uint8_t> input{};
  /**
  * @brief Read position within the fed bytes.
  */
  uint32_t index{0};
};