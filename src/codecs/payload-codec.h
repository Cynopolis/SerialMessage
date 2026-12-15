/**
 * @file payload-codec.h
 * @brief Argument payload codec: frames decoded into int32 arguments.
 *
 * PayloadCodec is the argument-style specialization of FrameCodec: it adds
 * the int32 argument view (TextArgsCodec decodes "!128,4096;"-style text
 * into it). Codecs that decode structured messages instead of flat argument
 * lists implement FrameCodec directly and expose the payload through its
 * message channel.
 */
#pragma once

#include "codecs/frame-codec.h"

#include <cstdint>
#include <span>

/**
 * @brief A payload codec decoding frames into int32 arguments.
 *
 * Implementations own their storage; decoded values are exposed as views
 * valid until the next Decode() call.
 */
class PayloadCodec : public FrameCodec
{
public:
  PayloadCodec() = default;
  ~PayloadCodec() override = default;

  // Codecs are referenced through references; not copyable or movable.
  PayloadCodec(const PayloadCodec &) = delete;
  PayloadCodec &operator=(const PayloadCodec &) = delete;
  PayloadCodec(PayloadCodec &&) = delete;
  PayloadCodec &operator=(PayloadCodec &&) = delete;

  /**
   * @brief Access the decoded arguments
   * @return a view over the arguments (valid until the next Decode())
   */
  virtual std::span<const int32_t> Args() const = 0;

  /**
   * @brief Query the argument capacity
   * @return maximum number of arguments this codec retains
   */
  virtual uint32_t MaxArgs() const = 0;

  /**
   * @brief Argument codecs carry no typed message
   * @return nullptr (no message type)
   */
  const void *MessageType() const override { return nullptr; }

  /**
   * @brief Argument codecs carry no typed message
   * @return a pointer to an empty sentinel byte (never dereferenced)
   */
  const void *Message() const override
  {
    static constexpr uint8_t emptyMessage{0};
    return &emptyMessage;
  }
};