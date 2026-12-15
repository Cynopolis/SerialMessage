/**
 * @file message-parser.h
 * @brief The public facade: composes the framing, payload, and dispatch
 * layers over a ByteSource and implements Messageable.
 *
 * The parser is composed at construction: the caller owns a
 * ByteSource, a Framing, a payload codec, and a
 * Dispatcher, and passes them in by reference. The parser only knows
 * these interfaces, never a concrete composition. A PayloadCodec routes
 * decoded frames to the dispatcher's argument channel; any other
 * FrameCodec routes to the message channel.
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
   * @param codec the payload codec decoding frames into messages
   * @param callbackDispatcher the dispatch table receiving decoded results
   */
  MessageParser(ByteSource &byteSource, Framing &framing, FrameCodec &codec,
                Dispatcher &callbackDispatcher);

  /**
   * @brief Construct an argument-routing parser composed from its layers
   * @param byteSource the transport to pump
   * @param framing the framing layer turning the byte stream into frames
   * @param codec the payload codec decoding frames into arguments
   * @param callbackDispatcher the dispatch table receiving decoded results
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
   * @return a view over the args array (empty when the codec decodes
   * messages instead of arguments)
   */
  std::span<const int32_t> GetArgs() override;

  /**
   * @brief Returns the capacity of the args array
   * @return the maximum number of args the codec can hold
   * (0 when the codec decodes messages instead of arguments)
   */
  uint32_t GetMaxArgs() override;

  /**
   * @brief Returns the number of args populated by the most recent frame
   * @return the number of args that have been populated for the current
   * message (0 when the codec decodes messages instead of arguments)
   */
  uint32_t GetPopulatedArgs() override;

  /**
   * @brief Register a callback function to be called when new data is received
   * @param callback the callback to register, with the message ID it handles
   * @return true if the callback was registered, false if the callback table
   * is full
   */
  bool RegisterCallback(const Callback &callback) override;

  /**
   * @brief Register a callback function to be called when a message arrives
   * @param callback the callback to register, built by MakeMessageCallback
   * @return true if the callback was registered, false if the message
   * callback table is full
   */
  bool RegisterMessageCallback(const MessageCallback &callback)
  {
    return callbackDispatcher.RegisterMessageCallback(callback);
  }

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
  * @brief Payload layer decoding frames; never null, never reassigned.
  */
  FrameCodec &codec;
  /**
  * @brief The codec as an argument codec, when it is one; nullptr for
  * message-style codecs, whose payloads never populate an args array.
  */
  PayloadCodec *argsCodec;
  /**
  * @brief Dispatch layer routing decoded results to handlers.
  */
  Dispatcher &callbackDispatcher;
};