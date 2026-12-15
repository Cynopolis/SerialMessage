#include "message-parser.h"

/**
 * @brief Construct a parser composed from its layers
 * @param byteSource the transport to pump
 * @param framing the framing layer turning the byte stream into frames
 * @param codec the payload codec decoding frames into messages
 * @param dispatcher the dispatch table receiving decoded results
 */
MessageParser::MessageParser(ByteSource &byteSource, Framing &framing, FrameCodec &codec,
                             Dispatcher &callbackDispatcher)
    : byteSource(byteSource), framing(framing), codec(codec), argsCodec(nullptr),
      callbackDispatcher(callbackDispatcher)
{
}

/**
 * @brief Construct an argument-routing parser composed from its layers
 * @param byteSource the transport to pump
 * @param framing the framing layer turning the byte stream into frames
 * @param codec the payload codec decoding frames into arguments
 * @param dispatcher the dispatch table receiving decoded results
 */
MessageParser::MessageParser(ByteSource &byteSource, Framing &framing, PayloadCodec &codec,
                             Dispatcher &callbackDispatcher)
    : byteSource(byteSource), framing(framing), codec(codec), argsCodec(&codec),
      callbackDispatcher(callbackDispatcher)
{
}

/**
 * @brief Pump the byte source, decoding and dispatching every complete
 * frame it finds; the returned result describes the last frame decoded
 * @return what this pump produced
 */
Messageable::ParseResult MessageParser::Update()
{
  // Pump the byte source through the framing layer until it drains, decoding
  // and dispatching every complete frame found. A burst of back-to-back
  // frames buffered in the transport is delivered by a single pump; the
  // returned result describes the last frame decoded (GetArgs() reflects
  // that same frame). Bytes after the last complete frame stay in the source
  // for the next Update().
  ParseResult outcome = ParseResult::NO_DATA;
  while (true)
  {
    while (!framing.FrameReady() && byteSource.available())
    {
      framing.ProcessByte(byteSource.read());
    }
    if (!framing.FrameReady())
    {
      break; // source drained without completing another frame
    }

    DecodeStatus status = codec.Decode(framing.FrameData(), framing.FrameLength());
    framing.ClearFrame();
    if (status == DecodeStatus::TOO_MANY_ARGS)
    {
      // Dropped frames report their reason instead of silently truncating.
      outcome = ParseResult::TOO_MANY_ARGS;
      continue;
    }
    if (status != DecodeStatus::OK)
    {
      outcome = (status == DecodeStatus::FRAME_TOO_LARGE) ? ParseResult::FRAME_TOO_LARGE
                                                          : ParseResult::PARSE_ERROR;
      continue;
    }

    if (codec.MessageType() != nullptr)
    {
      // Message-style codec: the decoded object travels type-erased; the
      // dispatcher invokes only handlers registered for its type tag.
      callbackDispatcher.DispatchMessage(codec.Message(), codec.MessageType());
      outcome = ParseResult::OK;
      continue;
    }

    ArgsResult result = argsCodec->Args();
    callbackDispatcher.Dispatch(result, codec.MessageId());
    outcome = result.size() > 0 ? ParseResult::OK : ParseResult::EMPTY_PAYLOAD;
  }
  return outcome;
}

/**
 * @brief Return a view of the args of the most recent frame
 * @return a view over the args array (empty for message-style codecs)
 */
std::span<const int32_t> MessageParser::GetArgs()
{
  return argsCodec != nullptr ? argsCodec->Args() : std::span<const int32_t>{};
}

/**
 * @brief Returns the capacity of the args array
 * @return the maximum number of args the codec can hold
 * (0 for message-style codecs)
 */
uint32_t MessageParser::GetMaxArgs()
{
  return argsCodec != nullptr ? argsCodec->MaxArgs() : 0;
}

/**
 * @brief Returns the number of args populated by the most recent frame
 * @return the number of args that have been populated for the current
 * message (0 for message-style codecs)
 */
uint32_t MessageParser::GetPopulatedArgs()
{
  return argsCodec != nullptr ? static_cast<uint32_t>(argsCodec->Args().size()) : 0;
}

/**
 * @brief Register a callback function to be called when new data is received
 * @param callback the callback to register, with the message ID it handles
 * @return true if the callback was registered, false if the callback table
 * is full
 */
bool MessageParser::RegisterCallback(const Callback &callback)
{
  return callbackDispatcher.Register(callback);
}