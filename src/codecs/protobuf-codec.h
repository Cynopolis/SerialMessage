/**
 * @file protobuf-codec.h
 * @brief Protocol Buffers payload codec: decodes wire-format frames into a
 * generated Embedded Proto message.
 *
 * The message channel of FrameCodec in action: the decoded object is owned
 * by the codec and handed to dispatch type-erased, while handlers registered
 * through callbacks::MakeMessageCallback receive it with its generated type.
 *
 * Requires the Embedded Proto library headers on the include path (enable
 * SERIALMESSAGE_BUILD_PROTOBUF_CODEC in a SerialMessage CMake build, or add
 * the library's include directory yourself in an ESP-IDF component build).
 */
#pragma once

#include "codecs/frame-codec.h"
#include "codecs/message-type-tag.h"

#include <EmbeddedProto/Errors.h>
#include <EmbeddedProto/ReadBufferFixedSize.h>

#include <cstdint>
#include <cstring>

/**
 * @brief Decodes Protocol Buffers wire-format frames into a message.
 *
 * Frames larger than MAX_FRAME_LENGTH are rejected, never truncated: a
 * clipped protobuf frame would parse to garbage rather than fail cleanly.
 *
 * @tparam DecodedMessageType a generated Embedded Proto message type
 * (named apart from the MessageType() member, which would otherwise shadow
 * it inside the class body)
 * @tparam MAX_FRAME_LENGTH capacity of the internal read buffer; must be at
 * least as large as the longest frame the framing layer can produce
 */
template <typename DecodedMessageType, uint32_t MAX_FRAME_LENGTH>
class ProtobufCodec : public FrameCodec
{
public:
  ProtobufCodec() = default;
  ~ProtobufCodec() override = default;

  // Owns a fixed message; neither copyable nor movable.
  ProtobufCodec(const ProtobufCodec &) = delete;
  ProtobufCodec &operator=(const ProtobufCodec &) = delete;
  ProtobufCodec(ProtobufCodec &&) = delete;
  ProtobufCodec &operator=(ProtobufCodec &&) = delete;

  /**
   * @brief Decode a wire-format frame into the message
   * @param frame the frame contents (without the framing markers)
   * @return ParseResult::OK, PARSE_ERROR on a malformed frame, or
   * FRAME_TOO_LARGE when the frame exceeds the codec's capacity
   */
  Messageable::ParseResult Decode(std::span<const uint8_t> frame) override
  {
    if (frame.size() > MAX_FRAME_LENGTH)
    {
      return Messageable::ParseResult::FRAME_TOO_LARGE;
    }

    message.clear();
    EmbeddedProto::ReadBufferFixedSize<MAX_FRAME_LENGTH> readBuffer;
    memcpy(readBuffer.get_data(), frame.data(), frame.size());
    readBuffer.set_bytes_written(static_cast<uint32_t>(frame.size()));

    return message.deserialize(readBuffer) == EmbeddedProto::Error::NO_ERRORS
               ? Messageable::ParseResult::OK
               : Messageable::ParseResult::PARSE_ERROR;
  }

  /**
   * @brief Message routing uses type tags, not IDs
   * @return 0
   */
  int32_t MessageId() const override { return 0; }

  /**
   * @brief Identify the decoded message type
   * @return the MessageType tag of the generated message type
   */
  const void *MessageType() const override { return MessageTypeTag<DecodedMessageType>::Value(); }

  /**
   * @brief Access the decoded message, type-erased
   * @return a pointer to the message (valid until the next Decode())
   */
  const void *Message() const override { return &message; }

private:
  /**
   * @brief The message populated by the most recent successful Decode().
   */
  DecodedMessageType message;
};