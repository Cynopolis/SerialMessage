/**
 * @file text-args-codec.h
 * @brief Text payload codec: decodes frames of the form "aaa,bbb,ccc" into
 * a fixed array of int32 arguments.
 *
 * The payload-decoding logic extracted from Message::parseData() (phase 2
 * of the separation-of-concerns refactor), now behind the PayloadCodec
 * interface so a ProtobufCodec can slot in beside it. It owns its scratch
 * buffer because strtok() destroys the frame in place.
 */
#pragma once

#include "codecs/payload-codec.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>

/**
 * @brief Decodes comma-separated int32 text payloads.
 *
 * Preserves the historic strtok() behaviors: consecutive commas are
 * collapsed ("1,,2" yields two arguments) and non-numeric tokens parse via
 * the strtol-based atoi() equivalent (so "1!2" yields 1). Tokens that do not
 * fit an int32 saturate at INT32_MAX / INT32_MIN instead of invoking
 * atoi()'s undefined overflow behavior.
 *
 * @tparam MAX_ARGS maximum number of arguments retained. Unlike the
 * original parseData(), a frame with more arguments than this does NOT
 * overflow: decoding stops at the capacity and returns
 * DecodeStatus::TOO_MANY_ARGS, keeping the arguments parsed so far.
 * @tparam MAX_FRAME_LENGTH capacity of the internal scratch buffer; must be
 * at least as large as the longest frame the framing layer can produce.
 */
template <uint32_t MAX_ARGS, uint32_t MAX_FRAME_LENGTH>
class TextArgsCodec : public PayloadCodec
{
public:
  TextArgsCodec() = default;
  ~TextArgsCodec() override = default;

  // Owns fixed buffers; neither copyable nor movable.
  TextArgsCodec(const TextArgsCodec &) = delete;
  TextArgsCodec &operator=(const TextArgsCodec &) = delete;
  TextArgsCodec(TextArgsCodec &&) = delete;
  TextArgsCodec &operator=(TextArgsCodec &&) = delete;

  /**
   * @brief Decode a frame into the arguments array.
   * @param frame frame contents (without the framing markers)
   * @param length number of bytes in the frame
   * @return DecodeStatus::OK, or TOO_MANY_ARGS if the frame exceeds capacity
   */
  DecodeStatus Decode(const uint8_t *frame, uint32_t length) override
  {
    // strtok() replaces commas with \0, so work on a private copy. Text
    // frames are ASCII by convention, so reinterpreting the opaque frame
    // bytes as char for the tokenizer is safe.
    if (length >= MAX_FRAME_LENGTH)
    {
      length = MAX_FRAME_LENGTH - 1; // defensive clamp; the framing never exceeds
    }
    memcpy(scratch, frame, length);
    scratch[length] = '\0';

    populatedArguments = 0;
    char *token = strtok(scratch, ","); // get the first part
    while (token != nullptr)
    {
      if (populatedArguments >= MAX_ARGS)
      {
        return DecodeStatus::TOO_MANY_ARGS; // stop; no out-of-bounds write
      }
      arguments[populatedArguments] = parseSaturatedToken(token);
      populatedArguments++;
      token = strtok(nullptr, ","); // continue where the last call left off
    }
    return DecodeStatus::OK;
  }

  /**
   * @brief The message ID convention: the first parsed argument.
   * Returns 0 for an empty frame (the original code read an
   * indeterminate arguments[0] here; this is a deliberate hardening).
   * @return the first parsed argument, or 0 for an empty frame
   */
  int32_t MessageId() const override { return populatedArguments > 0 ? arguments[0] : 0; }

  /**
   * @brief Access the decoded arguments.
   * @return a view over the arguments (valid until the next Decode())
   */
  std::span<const int32_t> Args() const override { return {arguments.data(), populatedArguments}; }

  /**
   * @brief Query the argument capacity.
   * @return maximum number of arguments this codec retains
   */
  uint32_t MaxArgs() const override { return MAX_ARGS; }

private:
  /**
   * @brief Parse one token, saturating at the int32 limits
   *
   * atoi() has undefined behavior when the token overflows an int; strtol()
   * saturates at the long limits (and sets errno), which are at least as wide,
   * so clamping those to int32 is always defined.
   * @param token the NUL-terminated text token to convert
   * @return the token's value, clamped to [INT32_MIN, INT32_MAX]
   */
  static int32_t parseSaturatedToken(const char *token)
  {
    const long value = strtol(token, nullptr, 10);
    if (value > INT32_MAX)
    {
      return INT32_MAX;
    }
    if (value < INT32_MIN)
    {
      return INT32_MIN;
    }
    return static_cast<int32_t>(value);
  }

  /**
  * @brief Scratch copy of the frame; strtok() destroys its input.
  */
  char scratch[MAX_FRAME_LENGTH];
  /**
  * @brief Storage for the decoded arguments.
  */
  std::array<int32_t, MAX_ARGS> arguments{};
  /**
  * @brief Number of arguments populated by the most recent Decode().
  */
  uint32_t populatedArguments{0};
};
