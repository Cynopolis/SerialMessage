/**
 * @file frame-codec.h
 * @brief Payload codec base: turns complete frames into decoded payloads.
 *
 * FrameCodec is the interface the parser knows; every wire format (text
 * arguments, structured messages, ...) implements it. Codecs that decode
 * structured messages expose the decoded object through the message channel
 * (MessageType()/Message()); codecs that decode flat argument lists derive
 * PayloadCodec instead and keep the argument view.
 */
#pragma once

#include "messageable.h"

#include <cstdint>

/**
 * @brief A payload codec decoding frames into typed payloads.
 *
 * Implementations own their storage; decoded values are exposed as views
 * valid until the next Decode() call.
 */
class FrameCodec
{
public:
  FrameCodec() = default;
  virtual ~FrameCodec() = default;

  // Codecs are referenced through references; not copyable or movable.
  FrameCodec(const FrameCodec &) = delete;
  FrameCodec &operator=(const FrameCodec &) = delete;
  FrameCodec(FrameCodec &&) = delete;
  FrameCodec &operator=(FrameCodec &&) = delete;

  /**
   * @brief Decode a frame into this codec's payload
   * @param frame frame contents (without the framing markers)
   * @param length number of bytes in the frame
   * @return the ParseResult describing the outcome
   */
  virtual Messageable::ParseResult Decode(const uint8_t *frame, uint32_t length) = 0;

  /**
   * @brief The message ID this frame routes to
   * @return the ID this frame's payload decodes to (0 when the codec has
   * no ID convention, e.g. when routing is done by message type)
   */
  virtual int32_t MessageId() const = 0;

  /**
   * @brief Identify the type of the decoded message
   * @return a unique sentinel for the codec's message type, or nullptr for
   * codecs that decode flat argument lists instead of messages
   */
  virtual const void *MessageType() const = 0;

  /**
   * @brief Access the decoded message, type-erased
   * @return a pointer to the message (valid only while MessageType() !=
   * nullptr and until the next Decode())
   */
  virtual const void *Message() const = 0;
};