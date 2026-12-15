/**
 * @file text-args-codec.h
 * @brief Payload codec layer: decodes text frames of the form
 * "aaa,bbb,ccc" into a fixed array of int32 arguments.
 *
 * This is the payload-decoding logic extracted from Message::parseData()
 * (phase 2 of the separation-of-concerns refactor). It owns its scratch
 * buffer because strtok() destroys the frame in place, and it is the seam
 * a future ProtobufCodec will slot into.
 */
#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>

/**
 * @brief Parse one token, saturating at the int32 limits
 *
 * atoi() has undefined behavior when the token overflows an int; strtol()
 * saturates at the long limits (and sets errno), which are at least as wide,
 * so clamping those to int32 is always defined.
 * @param token the NUL-terminated text token to convert
 * @return the token's value, clamped to [INT32_MIN, INT32_MAX]
 */
inline int32_t parseSaturatedInt32(const char *token) {
  const long value = strtol(token, nullptr, 10);
  if (value > INT32_MAX) {
    return INT32_MAX;
  }
  if (value < INT32_MIN) {
    return INT32_MIN;
  }
  return static_cast<int32_t>(value);
}

/** @brief Result of decoding a frame. */
enum class DecodeStatus {
  OK, ///< frame decoded (possibly to zero arguments)
  TOO_MANY_ARGS ///< frame contained more arguments than MAX_ARGS; stopped
};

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
 * at least as large as the longest frame the facade can produce.
 */
template <uint32_t MAX_ARGS, uint32_t MAX_FRAME_LENGTH>
class TextArgsCodec {
public:
  TextArgsCodec() = default;
  ~TextArgsCodec() = default;

  // Owns fixed buffers; neither copyable nor movable.
  TextArgsCodec(const TextArgsCodec &) = delete;
  TextArgsCodec &operator=(const TextArgsCodec &) = delete;
  TextArgsCodec(TextArgsCodec &&) = delete;
  TextArgsCodec &operator=(TextArgsCodec &&) = delete;

  /**
   * @brief Decode a NUL-terminated frame into the arguments array.
   * @param frame frame contents (without the framing markers)
   * @param length number of characters in the frame
   * @return DecodeStatus::OK, or TOO_MANY_ARGS if the frame exceeds capacity
   */
  DecodeStatus Decode(const char *frame, uint32_t length) {
    // strtok() replaces commas with \0, so work on a private copy.
    if (length >= MAX_FRAME_LENGTH) {
      length = MAX_FRAME_LENGTH - 1; // defensive clamp; the facade never exceeds
    }
    memcpy(scratch, frame, length);
    scratch[length] = '\0';

    populatedArguments = 0;
    char *token = strtok(scratch, ","); // get the first part
    while (token != nullptr) {
      if (populatedArguments >= MAX_ARGS) {
        return DecodeStatus::TOO_MANY_ARGS; // stop; no out-of-bounds write
      }
      arguments[populatedArguments] = parseSaturatedInt32(token);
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
  int32_t MessageId() const {
    return populatedArguments > 0 ? arguments[0] : 0;
  }

  /**
   * @brief Access the decoded arguments.
   * @return pointer to the arguments (valid up to Count())
   */
  int32_t *Args() { return arguments.data(); }

  /**
   * @brief Query the argument capacity.
   * @return maximum number of arguments this codec retains
   */
  uint32_t MaxArgs() const { return MAX_ARGS; }

  /**
   * @brief Count the decoded arguments.
   * @return number of arguments decoded from the most recent frame
   */
  uint32_t Count() const { return populatedArguments; }

private:
  /** @brief Scratch copy of the frame; strtok() destroys its input. */
  char scratch[MAX_FRAME_LENGTH];
  /** @brief Storage for the decoded arguments. */
  std::array<int32_t, MAX_ARGS> arguments{};
  /** @brief Number of arguments populated by the most recent Decode(). */
  uint32_t populatedArguments{0};
};