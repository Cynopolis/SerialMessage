/**
 * @file frame-decoder.h
 * @brief Framing layer: turns a raw byte stream into complete frames
 * delimited by the start ('!') and end (';') markers.
 *
 * This is the state machine extracted from Message::readSerial(). It owns
 * the receive buffer and nothing else — no parsing, no dispatch, no knowledge
 * of where the bytes come from. The caller feeds characters one at a time
 * with processByte() and polls frameReady().
 *
 * Byte-source coupling (ByteSource) and the Update()-driven pump come in
 * later refactor phases; for now the facade drives processByte() from its
 * getChar()/dataAvailable() hooks.
 */
#pragma once

#include <cstdint>

namespace framing {
/** Marker that starts a frame. */
constexpr char START_MARKER = '!';
/** Marker that ends a frame. */
constexpr char END_MARKER = ';';
} // namespace framing

/**
 * @brief Decodes a byte stream into complete frames.
 * @tparam FRAME_CAPACITY size of the internal receive buffer. The longest
 * frame that survives intact is FRAME_CAPACITY - 1 characters; the last slot
 * is always reserved for the NUL terminator the end marker writes.
 */
template <uint32_t FRAME_CAPACITY>
class FrameDecoder {
public:
  enum class State : uint8_t {
    IDLE,      ///< waiting for the start marker
    RECEIVING, ///< inside a frame, accumulating characters
    COMPLETE   ///< a full frame is available; ignored until clearFrame()
  };

  FrameDecoder() = default;

  // Owns a fixed buffer; not copyable.
  FrameDecoder(const FrameDecoder &) = delete;
  FrameDecoder &operator=(const FrameDecoder &) = delete;

  /**
   * @brief Feed one byte into the state machine.
   *
   * While COMPLETE this is a no-op: the facade stops feeding once
   * frameReady() is true, so leftover stream bytes stay in the source for
   * the next pump (preserving the old readSerial() guard semantics).
   */
  void processByte(char c) {
    if (state == State::RECEIVING) {
      if (c == framing::END_MARKER) {
        buffer[ndx] = '\0'; // terminate the frame
        length = ndx;
        ndx = 0;
        state = State::COMPLETE;
      } else {
        buffer[ndx] = c;
        ndx++;
        // Known quirk (pinned by tests): an over-long frame does not grow
        // the buffer. The last slot is overwritten by every excess
        // character until the end marker arrives, silently corrupting the
        // frame. The refactor plan keeps this behavior until it is
        // deliberately fixed.
        if (ndx >= FRAME_CAPACITY) {
          ndx = FRAME_CAPACITY - 1;
        }
      }
    } else if (state == State::IDLE) {
      if (c == framing::START_MARKER) {
        state = State::RECEIVING;
      }
    }
  }

  /** @brief True once a full frame (end marker seen) is available. */
  bool frameReady() const { return state == State::COMPLETE; }

  /** @brief NUL-terminated frame contents (valid while frameReady()). */
  const char *frameData() const { return buffer; }

  /** @brief Number of characters in the completed frame. */
  uint32_t frameLength() const { return length; }

  /** @brief Release a completed frame; the decoder returns to IDLE. */
  void clearFrame() { state = State::IDLE; }

private:
  char buffer[FRAME_CAPACITY];
  uint32_t ndx{0};
  uint32_t length{0};
  State state{State::IDLE};
};