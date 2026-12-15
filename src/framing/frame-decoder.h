/**
 * @file frame-decoder.h
 * @brief Marker-delimited text framing: turns a raw byte stream into
 * complete frames delimited by the start ('!') and end (';') markers.
 *
 * It owns the receive buffer and nothing else — no parsing, no dispatch, no
 * knowledge of where the bytes come from. The caller feeds bytes one
 * at a time with ProcessByte() and polls FrameReady(); MessageParser drives
 * it from its ByteSource.
 */
#pragma once

#include "framing/framing.h"

#include <array>
#include <cstdint>

/**
 * @brief Decodes a byte stream into complete '!' ... ';' frames.
 * @tparam FRAME_CAPACITY size of the internal receive buffer. The longest
 * frame that survives intact is FRAME_CAPACITY - 1 characters; the last slot
 * is always reserved for the NUL terminator the end marker writes. Frames
 * that would exceed the buffer are dropped, never delivered corrupted.
 */
template <uint32_t FRAME_CAPACITY>
class FrameDecoder : public Framing
{
public:
  /**
  * @brief Marker that starts a text frame.
  */
  static constexpr char START_MARKER = '!';
  /**
  * @brief Marker that ends a text frame.
  */
  static constexpr char END_MARKER = ';';

  /** 
  * @brief Lifecycle states of the framing state machine. 
  */
  enum class State : uint8_t
  {
    IDLE,      ///< waiting for the start marker
    RECEIVING, ///< inside a frame, accumulating characters
    COMPLETE,  ///< a full frame is available; ignored until ClearFrame()
    OVERLONG   ///< frame exceeded the buffer; discarded at the end marker
  };

  FrameDecoder() = default;
  ~FrameDecoder() override = default;

  // Owns a fixed buffer; neither copyable nor movable.
  FrameDecoder(const FrameDecoder &) = delete;
  FrameDecoder &operator=(const FrameDecoder &) = delete;
  FrameDecoder(FrameDecoder &&) = delete;
  FrameDecoder &operator=(FrameDecoder &&) = delete;

  /**
   * @brief Feed one byte into the state machine.
   *
   * While COMPLETE this is a no-op: the parser stops feeding once
   * FrameReady() is true, so leftover stream bytes stay in the source for
   * the next pump.
   *
   * @param character the next byte from the stream
   */
  void ProcessByte(uint8_t character) override
  {
    switch (state)
    {
    case State::IDLE:
      processIdleByte(character);
      break;
    case State::RECEIVING:
      processFrameByte(character);
      break;
    case State::OVERLONG:
      processOverlongByte(character);
      break;
    case State::COMPLETE:
      // No-op: the parser stops feeding until ClearFrame() releases it.
      break;
    }
  }

  /**
   * @brief Check whether a full frame is available.
   * @return true once the end marker has been seen
   */
  bool FrameReady() const override { return state == State::COMPLETE; }

  /**
   * @brief Access the completed frame contents.
   * @return the frame bytes (valid while FrameReady(); read FrameLength()
   * bytes — the marker-delimited text format is ASCII by convention, but the
   * framing layer itself carries opaque bytes)
   */
  const uint8_t *FrameData() const override { return buffer.data(); }

  /**
   * @brief Measure the completed frame.
   * @return number of characters in the completed frame
   */
  uint32_t FrameLength() const override { return frameLength; }

  /**
  * @brief Release a completed frame; the decoder returns to IDLE.
  */
  void ClearFrame() override { state = State::IDLE; }

private:
  /**
   * @brief Handle one byte received while IDLE
   *
   * Only the start marker is meaningful here; every other byte is
   * ignored until a frame begins.
   * @param character the next byte from the stream
   */
  void processIdleByte(uint8_t character)
  {
    if (character == START_MARKER)
    {
      state = State::RECEIVING;
    }
  }

  /**
   * @brief Handle one byte received while RECEIVING
   *
   * The end marker completes the frame; a byte with no room left in the
   * buffer drops the whole frame; anything else is appended.
   * @param character the next byte from the stream
   */
  void processFrameByte(uint8_t character)
  {
    if (character == END_MARKER)
    {
      buffer[bufferIndex] = '\0'; // terminate the frame
      frameLength = bufferIndex;
      bufferIndex = 0;
      state = State::COMPLETE;
    }
    else if (bufferIndex >= FRAME_CAPACITY - 1)
    {
      // No room left for this character plus the terminator the end
      // marker needs. Dropping the whole frame keeps bad data out of
      // the parser.
      state = State::OVERLONG;
    }
    else
    {
      buffer[bufferIndex] = character;
      bufferIndex++;
    }
  }

  /**
   * @brief Handle one byte received while OVERLONG
   *
   * Swallow the rest of the discarded frame so the next start marker
   * is honored.
   * @param character the next byte from the stream
   */
  void processOverlongByte(uint8_t character)
  {
    if (character == END_MARKER)
    {
      bufferIndex = 0;
      state = State::IDLE;
    }
  }

  /**
  * @brief Storage for the frame currently being received.
  */
  std::array<uint8_t, FRAME_CAPACITY> buffer{};
  /**
  * @brief Write position within buffer; never reaches FRAME_CAPACITY - 1.
  */
  uint32_t bufferIndex{0};
  /**
  * @brief Length of the most recent completed frame.
  */
  uint32_t frameLength{0};
  /**
  * @brief Current state of the framing state machine.
  */
  State state{State::IDLE};
};
