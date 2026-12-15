/**
 * @file payload-codec.h
 * @brief Payload codec interface: turns complete frames into decoded values.
 *
 * The seam a ProtobufCodec (or any other wire format) slots into:
 * TextArgsCodec decodes "!128,4096;"-style text into int32 arguments; a
 * protobuf codec would decode binary frames into a generated message type.
 * The parser only knows this interface, never a concrete codec.
 */
#pragma once

#include <cstdint>
#include <span>

/**
* @brief Result of decoding a frame.
*/
enum class DecodeStatus
{
  OK,           ///< frame decoded (possibly to zero arguments)
  TOO_MANY_ARGS ///< frame exceeded the codec's argument capacity; stopped
};

/**
 * @brief A payload codec decoding frames into arguments.
 *
 * Implementations own their storage; decoded values are exposed as views
 * valid until the next Decode() call.
 */
class PayloadCodec
{
public:
  PayloadCodec() = default;
  virtual ~PayloadCodec() = default;

  // Codecs are referenced through references; not copyable or movable.
  PayloadCodec(const PayloadCodec &) = delete;
  PayloadCodec &operator=(const PayloadCodec &) = delete;
  PayloadCodec(PayloadCodec &&) = delete;
  PayloadCodec &operator=(PayloadCodec &&) = delete;

  /**
   * @brief Decode a NUL-terminated frame into arguments
   * @param frame frame contents (without the framing markers)
   * @param length number of characters in the frame
   * @return DecodeStatus::OK, or TOO_MANY_ARGS if the frame exceeds capacity
   */
  virtual DecodeStatus Decode(const char *frame, uint32_t length) = 0;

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
   * @brief The message ID convention used for callback dispatch
   * @return the ID this frame's payload decodes to (0 when none)
   */
  virtual int32_t MessageId() const = 0;
};
