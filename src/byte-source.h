/**
 * @file byte-source.h
 * @brief Transport layer interface: a readable stream of bytes.
 *
 * This is the seam between hardware drivers and the parser (phase 4 of the
 * separation-of-concerns refactor). Drivers stop inheriting from
 * Message<...> and become small ByteSource adapters over their transport;
 * the facade pulls bytes through this interface.
 */
#pragma once

#include <cstdint>

class ByteSource
{
public:
  ByteSource() = default;
  virtual ~ByteSource() = default;

  // Transports are referenced through pointers; not copyable or movable.
  ByteSource(const ByteSource &) = delete;
  ByteSource &operator=(const ByteSource &) = delete;
  ByteSource(ByteSource &&) = delete;
  ByteSource &operator=(ByteSource &&) = delete;

  /**
   * @brief Check whether bytes are pending
   * @return true if at least one byte can be read
   */
  virtual bool available() = 0;

  /**
   * @brief Read the next byte from the stream
   * @return the next byte; only valid after available() returned true.
   * Unsigned so binary payloads (which may contain any byte value, including
   * 0x00 and values with the sign bit set) survive the transport unharmed.
   */
  virtual uint8_t read() = 0;
};