/**
 * @file csv-codec.h
 * @brief CSV payload codec: decodes comma-separated frames of the form
 * "aaa,bbb,ccc" into a fixed array of int32 arguments.
 *
 * The PayloadCodec implementation for comma-separated text frames.
 * It owns its scratch buffer because strtok() destroys the frame in place.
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
 * @tparam MAX_ARGS maximum number of arguments retained. A frame with more
 * arguments than this does NOT overflow: decoding stops at the capacity and
 * returns ParseResult::TOO_MANY_ARGS, keeping the arguments parsed so far.
 * @tparam MAX_FRAME_LENGTH capacity of the internal scratch buffer; must be
 * at least as large as the longest frame the framing layer can produce.
 */
template <uint32_t MAX_ARGS, uint32_t MAX_FRAME_LENGTH>
class CsvCodec : public PayloadCodec
{
public:
  CsvCodec() = default;
  ~CsvCodec() override = default;

  // Owns fixed buffers; neither copyable nor movable.
  CsvCodec(const CsvCodec &) = delete;
  CsvCodec &operator=(const CsvCodec &) = delete;
  CsvCodec(CsvCodec &&) = delete;
  CsvCodec &operator=(CsvCodec &&) = delete;

  /**
   * @brief Decode a frame into the arguments array.
   * @param frame the frame contents (without the framing markers)
   * @return ParseResult::OK, or TOO_MANY_ARGS if the frame exceeds capacity
   */
  Messageable::ParseResult Decode(std::span<const uint8_t> frame) override
  {
    // strtok() replaces commas with \0, so work on a private copy. Text
    // frames are ASCII by convention, so reinterpreting the opaque frame
    // bytes as char for the tokenizer is safe.
    uint32_t length = static_cast<uint32_t>(frame.size());
    if (length >= MAX_FRAME_LENGTH)
    {
      length = MAX_FRAME_LENGTH - 1; // defensive clamp; the framing never exceeds
    }
    memcpy(scratch.data(), frame.data(), length);
    scratch[length] = '\0';

    populatedArguments = 0;
    char *token = strtok(scratch.data(), ","); // get the first part
    while (token != nullptr)
    {
      if (populatedArguments >= MAX_ARGS)
      {
        return Messageable::ParseResult::TOO_MANY_ARGS; // stop; no out-of-bounds write
      }
      arguments[populatedArguments] = parseSaturatedToken(token);
      populatedArguments++;
      token = strtok(nullptr, ","); // continue where the last call left off
    }
    return Messageable::ParseResult::OK;
  }

  /**
   * @brief The message ID convention: the first parsed argument.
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
  std::array<char, MAX_FRAME_LENGTH> scratch{};
  /**
   * @brief Storage for the decoded arguments.
   */
  std::array<int32_t, MAX_ARGS> arguments{};
  /**
   * @brief Number of arguments populated by the most recent Decode().
   */
  uint32_t populatedArguments{0};
};
