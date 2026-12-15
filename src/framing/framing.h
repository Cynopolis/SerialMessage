/**
 * @file framing.h
 * @brief Framing interface: turns a raw byte stream into complete frames.
 *
 * The seam between the transport and the payload layers. FrameDecoder is
 * the marker-delimited text implementation ("!" ... ";"); a future binary
 * protocol (length-prefixed, COBS, ...) slots in behind the same interface
 * without the parser knowing.
 */
#pragma once

#include <cstdint>

/**
 * @brief A framing layer turning a byte stream into complete frames.
 *
 * Implementations own their buffering and state; the parser feeds bytes one
 * at a time with ProcessByte() and polls FrameReady(). While a frame is
 * ready, ProcessByte() is a no-op until ClearFrame() releases it.
 */
class Framing
{
public:
  Framing() = default;
  virtual ~Framing() = default;

  // Framings are referenced through references; not copyable or movable.
  Framing(const Framing &) = delete;
  Framing &operator=(const Framing &) = delete;
  Framing(Framing &&) = delete;
  Framing &operator=(Framing &&) = delete;

  /**
   * @brief Feed one byte into the framing state machine
   * @param character the next byte from the stream
   */
  virtual void ProcessByte(uint8_t character) = 0;

  /**
   * @brief Check whether a full frame is available
   * @return true once a complete frame has been received
   */
  virtual bool FrameReady() const = 0;

  /**
   * @brief Access the completed frame contents
   * @return the frame bytes (valid while FrameReady(); read FrameLength()
   * bytes — binary payloads may contain any byte value, including 0x00)
   */
  virtual const uint8_t *FrameData() const = 0;

  /**
   * @brief Measure the completed frame
   * @return number of characters in the completed frame
   */
  virtual uint32_t FrameLength() const = 0;

  /**
  * @brief Release a completed frame; the framing returns to its idle state
  */
  virtual void ClearFrame() = 0;
};
