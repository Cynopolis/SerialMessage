/**
 * @file message-parser.h
 * @brief The public facade: composes the framing, payload, and dispatch
 * layers over a ByteSource and implements Messageable.
 *
 * This replaces the old monolithic Message<...> template (phases 1-5 of the
 * separation-of-concerns refactor). Consumers either use the concrete parser
 * for typed access or hold Messageable pointers/references and never name
 * the template parameters.
 */
#pragma once

#include "byte-source.h"
#include "callback-dispatcher.h"
#include "frame-decoder.h"
#include "message-callback.h"
#include "messageable.h"
#include "text-args-codec.h"
#include <cstdint>

/**
 * @brief Pumps a ByteSource through framing, decoding, and dispatch.
 * @tparam FRAME_CAPACITY frame buffer size; the longest intact frame is
 * FRAME_CAPACITY - 1 characters
 * @tparam MAX_ARGS argument capacity of the text payload codec
 * @tparam MAX_CALLBACKS capacity of the callback dispatch table
 */
template <uint32_t FRAME_CAPACITY, uint32_t MAX_ARGS, uint32_t MAX_CALLBACKS>
class MessageParser : public Messageable {
public:
  /**
   * @brief Construct a parser over a byte source
   * @param byteSource the transport to pump; must outlive the parser
   */
  MessageParser(ByteSource &byteSource);

  ~MessageParser() override = default;

  // Owns fixed layers and a source reference; neither copyable nor movable.
  MessageParser(const MessageParser &) = delete;
  MessageParser &operator=(const MessageParser &) = delete;
  MessageParser(MessageParser &&) = delete;
  MessageParser &operator=(MessageParser &&) = delete;

  /**
   * @brief Pump the byte source, decoding and dispatching every complete
   * frame it finds; the returned result describes the last frame decoded
   * @return what this pump produced
   */
  ParseResult Update() override;

  /**
   * @brief Return a pointer to the args array of the most recent frame
   * @return a pointer to the args array
   */
  int32_t *GetArgs() override;

  /**
   * @brief Returns the capacity of the args array
   * @return the maximum number of args the parser can hold
   */
  uint32_t GetMaxArgs() override;

  /**
   * @brief Returns the number of args populated by the most recent frame
   * @return the number of args that have been populated for the current
   * message
   */
  uint32_t GetPopulatedArgs() override;

  /**
   * @brief Register a callback function to be called when new data is received
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the callback table
   * is full
   */
  bool RegisterCallback(const callback_intf::Callback &callback) override;

private:
  /** @brief The transport being pumped; never null, never reassigned. */
  ByteSource &byteSource;
  /** @brief Framing state machine turning the byte stream into frames. */
  FrameDecoder<FRAME_CAPACITY> frameDecoder;
  /** @brief Payload decoder turning frames into int32 arguments. */
  TextArgsCodec<MAX_ARGS, FRAME_CAPACITY> argsCodec;
  /** @brief Dispatch layer routing decoded results to handlers. */
  CallbackDispatcher<MAX_CALLBACKS> callbackDispatcher;
};

#ifndef MESSAGE_PARSER_H_
#define MESSAGE_PARSER_H_
#include "message-parser.cpp"
#endif // MESSAGE_PARSER_H_