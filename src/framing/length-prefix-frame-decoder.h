/**
 * @file length-prefix-frame-decoder.h
 * @brief Length-prefixed binary framing: turns a raw byte stream into
 * complete frames of the wire form [length][payload...], where the leading
 * byte declares the payload size in bytes.
 *
 * The binary counterpart to the marker-delimited FrameDecoder: payload
 * bytes are opaque (any value, including marker bytes and 0x00), so no
 * in-band delimiter can corrupt or split a frame. A frame declaring more
 * bytes than the buffer can hold is dropped, and because the declared size
 * is known exactly, the framing resyncs after precisely those bytes —
 * no delimiter scanning needed.
 */
#pragma once

#include "framing/framing.h"

#include <array>
#include <cstdint>

/**
 * @brief Decodes a byte stream into complete length-prefixed frames.
 * @tparam FRAME_CAPACITY size of the internal receive buffer; a frame
 * declaring up to FRAME_CAPACITY payload bytes survives intact, and frames
 * declaring more are dropped and skipped exactly.
 */
template <uint32_t FRAME_CAPACITY>
class LengthPrefixedFraming : public Framing
{
public:
  LengthPrefixedFraming() = default;
  ~LengthPrefixedFraming() override = default;

  // Owns a fixed buffer; neither copyable nor movable.
  LengthPrefixedFraming(const LengthPrefixedFraming &) = delete;
  LengthPrefixedFraming &operator=(const LengthPrefixedFraming &) = delete;
  LengthPrefixedFraming(LengthPrefixedFraming &&) = delete;
  LengthPrefixedFraming &operator=(LengthPrefixedFraming &&) = delete;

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
      processHeaderByte(character);
      break;
    case State::RECEIVING:
      processPayloadByte(character);
      break;
    case State::SKIPPING:
      processSkippedByte();
      break;
    case State::COMPLETE:
      // No-op: the parser stops feeding until ClearFrame() releases it.
      break;
    }
  }

  /**
   * @brief Check whether a full frame is available
   * @return true once the declared payload has been received
   */
  bool FrameReady() const override { return state == State::COMPLETE; }

  /**
   * @brief Access the completed frame contents
   * @return the frame bytes (valid while FrameReady(); read FrameLength()
   * bytes — payload is opaque binary)
   */
  const uint8_t *FrameData() const override { return buffer.data(); }

  /**
   * @brief Measure the completed frame
   * @return number of bytes in the completed frame
   */
  uint32_t FrameLength() const override { return frameLength; }

  /**
   * @brief Release a completed frame; the framing returns to its idle state
   */
  void ClearFrame() override { state = State::IDLE; }

private:
  /**
   * @brief Lifecycle states of the framing state machine.
   */
  enum class State : uint8_t
  {
    IDLE,       ///< waiting for the length header
    RECEIVING,  ///< inside a frame, accumulating payload bytes
    COMPLETE,   ///< a full frame is available; ignored until ClearFrame()
    SKIPPING    ///< frame exceeded the buffer; skipping its declared bytes
  };

  /**
   * @brief Handle the length header byte received while IDLE
   *
   * The first byte of a frame is the payload length; it selects whether
   * the framing starts receiving, completes an empty frame, or skips an
   * oversized one.
   * @param character the header byte declaring the payload size
   */
  void processHeaderByte(uint8_t character)
  {
    frameLength = character;
    if (frameLength > FRAME_CAPACITY)
    {
      // The declared size is known, so the oversized frame can be
      // skipped byte-exactly instead of scanned for.
      bytesToSkip = frameLength;
      frameLength = 0;
      state = State::SKIPPING;
    }
    else if (frameLength == 0)
    {
      // A zero-length header completes an empty frame immediately.
      state = State::COMPLETE;
    }
    else
    {
      bufferIndex = 0;
      state = State::RECEIVING;
    }
  }

  /**
   * @brief Store one payload byte received while RECEIVING
   * @param character the payload byte
   */
  void processPayloadByte(uint8_t character)
  {
    buffer[bufferIndex++] = character;
    if (bufferIndex >= frameLength)
    {
      bufferIndex = 0;
      state = State::COMPLETE;
    }
  }

  /**
   * @brief Swallow one byte of an oversized frame while SKIPPING
   */
  void processSkippedByte()
  {
    if (--bytesToSkip == 0)
    {
      state = State::IDLE;
    }
  }

  /**
  * @brief Storage for the frame currently being received.
  */
  std::array<uint8_t, FRAME_CAPACITY> buffer{};
  /**
  * @brief Write position within buffer; reaches frameLength exactly.
  */
  uint32_t bufferIndex{0};
  /**
  * @brief Declared payload length of the frame being received or complete.
  */
  uint32_t frameLength{0};
  /**
  * @brief Bytes left to swallow for a skipped oversized frame.
  */
  uint32_t bytesToSkip{0};
  /**
  * @brief Current state of the framing state machine.
  */
  State state{State::IDLE};
};