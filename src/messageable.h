/**
 * @file messageable.h
 * @brief Type-erased interface for message parsers.
 *
 * Messageable lets consumers hold pointers/references to parser objects
 * without knowing (or specifying) the template parameters of the concrete
 * MessageParser<FRAME_CAPACITY, MAX_ARGS, MAX_CALLBACKS> class. Code that
 * only needs to pump and dispatch can depend on Messageable instead.
 */
#pragma once

#include "message-callback.h"
#include <cstdint>

/** @brief What a single Update() pump produced. */
enum class ParseResult : uint8_t {
  NO_DATA,        ///< no complete frame arrived this pump
  OK,             ///< a frame decoded to one or more arguments
  EMPTY_PAYLOAD,  ///< a frame decoded to zero arguments
  TOO_MANY_ARGS   ///< a frame exceeded the argument capacity and was dropped
};

class Messageable {
public:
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
   * @brief Return a pointer to the args array of the most recent frame
   *
   * Text-payload specific: a protobuf-backed parser will not have an
   * int32 args array. Valid until the next successful Update().
   * @return a pointer to the args array
   */
  virtual int32_t *GetArgs() = 0;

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
  virtual bool RegisterCallback(const callback_intf::Callback &callback) = 0;
};