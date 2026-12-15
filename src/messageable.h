/**
 * @file messageable.h
 * @brief Type-erased interface for message parsers.
 *
 * Messageable lets consumers hold pointers/references to parser objects
 * without knowing the concrete composition (framing, codec, dispatcher).
 * Code that only needs to pump and dispatch can depend on Messageable
 * instead.
 */
#pragma once

#include "callbacks/message-callback.h"
#include <cstdint>
#include <span>

class Messageable
{
public:
  /**
   * @brief What a single Update() pump produced.
   */
  enum class ParseResult : uint8_t
  {
    NO_DATA,         ///< no complete frame arrived this pump
    OK,              ///< a frame decoded and dispatched successfully
    EMPTY_PAYLOAD,   ///< a frame decoded to zero arguments
    TOO_MANY_ARGS,   ///< a frame exceeded the codec's argument capacity
    PARSE_ERROR,     ///< a frame arrived but the codec could not decode it
    FRAME_TOO_LARGE  ///< a frame exceeded the codec's capacity
  };

  Messageable() = default;
  virtual ~Messageable() = default;

  // Parsers are referenced through pointers; not copyable or movable.
  Messageable(const Messageable &) = delete;
  Messageable &operator=(const Messageable &) = delete;
  Messageable(Messageable &&) = delete;
  Messageable &operator=(Messageable &&) = delete;

  /**
   * @brief Pump the byte source, decoding and dispatching every complete
   * frame it finds; the returned result describes the last frame decoded
   * @return what this pump produced
   */
  virtual ParseResult Update() = 0;

  /**
   * @brief Return a view of the args of the most recent frame
   *
   * Text-payload specific: a parser with a message-style codec exposes its
   * decoded message through a different accessor instead. Valid until the
   * next Update() that decodes a frame.
   * @return a view over the args array
   */
  virtual std::span<const int32_t> GetArgs() = 0;

  /**
   * @brief Returns the capacity of the args array
   * @return the maximum number of args the parser can hold
   */
  virtual uint32_t GetMaxArgs() = 0;

  /**
   * @brief Returns the number of args populated by the most recent frame
   * @return the number of args that have been populated for the current
   * message
   */
  virtual uint32_t GetPopulatedArgs() = 0;

  /**
   * @brief Register a callback function to be called when new data is received
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the callback table
   * is full
   */
  virtual bool RegisterCallback(const Callback &callback) = 0;
};