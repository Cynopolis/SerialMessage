/**
 * @file message-parser.h
 * @brief The public facade: composes the framing, payload, and dispatch
 * layers over a ByteSource and implements Messageable.
 *
 * This replaces the old monolithic Message<...> template (phases 1-5 of the
 * separation-of-concerns refactor) and the intermediate templated
 * MessageParser. The parser is composed at construction: the caller owns a
 * ByteSource, a Framing, a PayloadCodec, and a
 * Dispatcher, and passes them in by reference. Swapping the
 * text codec for a protobuf one changes nothing in this class.
 */
#pragma once

#include "byte-source.h"
#include "callbacks/callback-dispatcher.h"
#include "codecs/payload-codec.h"
#include "framing/framing.h"
#include "messageable.h"
#include <span>

/**
 * @brief Pumps a ByteSource through framing, decoding, and dispatch.
 *
 * All collaborators are referenced, never owned, and must outlive the
 * parser.
 */
class MessageParser : public Messageable
{
public:
  /**
   * @brief Construct a parser composed from its layers
   * @param byteSource the transport to pump
   * @param framing the framing layer turning the byte stream into frames
   * @param codec the payload codec decoding frames into arguments
   * @param dispatcher the dispatch table receiving decoded results
   */
  MessageParser(ByteSource &byteSource, Framing &framing, PayloadCodec &codec,
                Dispatcher &callbackDispatcher);

  ~MessageParser() override = default;

  // Owns references to injected layers; neither copyable nor movable.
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
   * @brief Return a view of the args of the most recent frame
   * @return a view over the args array
   */
  std::span<const int32_t> GetArgs() override;

  /**
   * @brief Returns the capacity of the args array
   * @return the maximum number of args the codec can hold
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
  bool RegisterCallback(const Callback &callback) override;

private:
  /**
  * @brief The transport being pumped; never null, never reassigned.
  */
  ByteSource &byteSource;
  /**
  * @brief Framing layer turning the byte stream into frames.
  */
  Framing &framing;
  /**
  * @brief Payload codec decoding frames into arguments.
  */
  PayloadCodec &codec;
  /**
  * @brief Dispatch layer routing decoded results to handlers.
  */
  Dispatcher &callbackDispatcher;
};