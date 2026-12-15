/**
 * @file message-parser.h
 * @brief The public facade: composes the framing, payload, and dispatch
 * layers over a ByteSource and implements Messageable.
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
   * @brief Pump the byte source, decoding and dispatching the complete
   * frames it finds, up to a bounded budget per pump; the returned result
   * describes the last frame decoded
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
   * @brief Maximum number of frames one Update() pump decodes and
   * dispatches. Frames beyond the budget are not lost: the remaining
   * bytes stay in the source (and the partial frame in the framing layer)
   * for the next Update().
   */
  static constexpr uint32_t MAX_FRAMES_PER_UPDATE{256};

  /**
   * @brief Maximum number of bytes one pump reads from the transport.
   * Nothing is lost at the cap: mid-frame bytes stay in the framing layer,
   * and bytes the framing discards were never payload. A source that keeps
   * data available but never completes a frame cannot spin the pump.
   */
  static constexpr uint32_t MAX_BYTES_PER_PUMP{1024};

  /**
   * @brief Pump the transport into the framing layer until a full frame
   * arrives, the source drains, or the pump's byte budget runs out
   * @return true if a full frame is ready to decode
   */
  bool pumpSourceIntoFraming();

  /**
   * @brief Decode the ready frame and clear it from the framing layer
   * @return the ParseResult describing the decode outcome
   */
  ParseResult decodeFrame();

  /**
   * @brief Dispatch the decoded frame through the message channel or the
   * argument channel
   * @return the ParseResult of the dispatch: OK, or EMPTY_PAYLOAD when an
   * argument frame carried no arguments
   */
  ParseResult dispatchDecodedFrame();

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