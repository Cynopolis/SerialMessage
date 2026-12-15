/**
 * @file framing.h
 */
#pragma once

#include <cstdint>
#include <span>

/**
 * @brief A framing layer turning a byte stream into complete frames.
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
   * @return a view over the frame bytes, covering exactly the completed
   * frame (valid while FrameReady(); payloads may contain any byte value,
   * including 0x00)
   */
  virtual std::span<const uint8_t> FrameData() const = 0;

  /**
   * @brief Release a completed frame; the framing returns to its idle state
   */
  virtual void ClearFrame() = 0;
};
